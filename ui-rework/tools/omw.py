#!/usr/bin/env python3
"""Launch and control OpenMW for UI automation.

Each running game uses its own profile folder under .automation/profiles/<name>/ in the
repository. The profile holds the game's config, settings, log, saves and screenshots, so a
run never reads or writes the user's own OpenMW config folder. The profile's openmw.cfg is
built from the user's openmw.cfg, which tells the game where the Morrowind data files are.

Run "omw.py <command> --help" for the options of each command.
"""

import argparse
import difflib
import json
import os
import re
import shlex
import shutil
import socket
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path

import savefile

REPO_ROOT = Path(__file__).resolve().parents[2]
AUTOMATION_DIR = REPO_ROOT / ".automation"
PROFILES_DIR = AUTOMATION_DIR / "profiles"
SCENARIOS_DIR = REPO_ROOT / "ui-rework" / "scenarios"
OUTPUT_DIR = AUTOMATION_DIR / "out"
# The cloud saves Worker, when a scenario runs it on this computer. See CloudService.
CLOUD_SERVICE_PORT = 8788
CLOUD_SERVICE_ADDRESS = f"http://127.0.0.1:{CLOUD_SERVICE_PORT}"
# Nothing listens here, so a game the harness starts never reaches the real cloud saves service by mistake.
NO_CLOUD_ADDRESS = "http://127.0.0.1:9"
LOG_ALLOWLIST = REPO_ROOT / "ui-rework" / "tools" / "log-allowlist.txt"
# Stored UI dumps for the golden lines. They hold Morrowind's text, so they stay out of the repository, and compare a
# run with an earlier one on the same machine.
GOLDEN_DIR = AUTOMATION_DIR / "golden"

# Log lines that fail a scenario: OpenMW's error level, and messages that mean something went wrong in a frame or in
# the game's objects.
LOG_ERROR_PATTERN = re.compile(r"^\[[0-9:.]+ E\]|Error in frame|Bad LiveCellRef|Fatal error")

# "launch --steam" asks Steam to start the game, so that Steam Input gives it a gamepad. Some controllers need
# this, such as the 2026 Steam Controller. Steam needs a non-Steam game shortcut to the openmw binary, with
# STEAM_LAUNCH_OPTIONS as its launch options. Those options never change, so the client points STEAM_CONFIG_LINK at
# the profile's config folder before each launch, and writes the other options into the profile's openmw.cfg.
STEAM_CONFIG_LINK = AUTOMATION_DIR / "steam-config"
STEAM_LAUNCH_OPTIONS = f'--replace=config --config "{STEAM_CONFIG_LINK}"'

# Window sizes for the target devices. See ui-rework/plan.md.
RESOLUTIONS = {
    "deck": (1280, 800),
    "tv1080": (1920, 1080),
    "tv4k": (3840, 2160),
    "fold": (2448, 1848),
    "fold-cover": (1972, 1248),
}

# openmw.cfg keys that the profile sets itself, so they are not copied from the user's file.
PROFILE_OWNED_CFG_KEYS = {"config", "user-data", "data-local", "resources", "replace", "no-sound"}

# Movies that play on startup and at the start of a new game. Each costs several seconds, so the profile leaves them
# out unless launch is given --movies.
STARTUP_MOVIE_FALLBACKS = {"Movies_Company_Logo", "Movies_Morrowind_Logo", "Movies_New_Game"}


class HarnessError(Exception):
    pass


class PortTaken(HarnessError):
    """Another game answered on the port a game was launched with, so the new game couldn't open it."""


def default_build_dir():
    env = os.environ.get("OMW_BUILD_DIR")
    if env:
        return Path(env)
    return REPO_ROOT / "MSVC2022_64" / "RelWithDebInfo"


def default_user_cfg():
    env = os.environ.get("OMW_USER_CFG")
    if env:
        return Path(env)
    # Modern Morrow's own config folder, or else OpenMW's, which a player who used OpenMW first already has.
    if sys.platform == "win32":
        folders = [Path.home() / "Documents" / "My Games" / name for name in ("Modern Morrow", "OpenMW")]
    else:
        folders = [Path.home() / ".config" / name for name in ("modern-morrow", "openmw")]
    for folder in folders:
        if (folder / "openmw.cfg").is_file():
            return folder / "openmw.cfg"
    return folders[-1] / "openmw.cfg"


def openmw_binary(build_dir):
    name = "openmw.exe" if sys.platform == "win32" else "openmw"
    path = build_dir / name
    if not path.is_file():
        raise HarnessError(f"{path} does not exist. Build the openmw target first.")
    return path


class Profile:
    def __init__(self, name):
        self.name = name
        self.root = PROFILES_DIR / name
        self.config_dir = self.root / "config"
        self.data_dir = self.root / "data"
        self.run_file = self.root / "run.json"
        self.stdout_file = self.root / "stdout.log"

    @property
    def log_file(self):
        return self.config_dir / "openmw.log"

    @property
    def crash_dump(self):
        # Written by OpenMW's crash handler, which then shows a "Fatal Error" message box and waits.
        return self.config_dir / "openmw-crash.dmp"

    def crash_message(self):
        if not self.crash_dump.is_file():
            return None
        return (f"The game crashed and is showing an error box. The dump is {self.crash_dump}. "
                f"Run 'omw.py stack -p {self.name}' for the call stack, then 'omw.py quit -p {self.name} --kill'.")

    def read_run(self):
        if not self.run_file.is_file():
            return None
        return json.loads(self.run_file.read_text(encoding="utf-8"))

    def write_run(self, info):
        self.run_file.write_text(json.dumps(info, indent=2), encoding="utf-8")


def process_alive(pid):
    """Whether the game's process is still running. The system can give a finished process's number to a new one, so
    the process must also be OpenMW."""
    if sys.platform == "win32":
        result = subprocess.run(
            ["tasklist", "/FI", f"PID eq {pid}", "/NH", "/FO", "CSV"],
            capture_output=True,
            text=True,
        )
        return any(f'"{pid}"' in row and row.lower().startswith('"openmw') for row in result.stdout.splitlines())
    try:
        os.kill(pid, 0)
    except OSError:
        return False
    comm = Path(f"/proc/{pid}/comm")
    return not comm.is_file() or comm.read_text(errors="replace").startswith("openmw")


def kill_process(pid):
    if sys.platform == "win32":
        subprocess.run(["taskkill", "/PID", str(pid), "/F"], capture_output=True)
    else:
        os.kill(pid, 9)


def write_openmw_cfg(profile, user_cfg, movies):
    if not user_cfg.is_file():
        raise HarnessError(
            f"{user_cfg} does not exist. Set OMW_USER_CFG to an openmw.cfg that lists the Morrowind data files."
        )
    lines = [
        "# Generated by ui-rework/tools/omw.py. Do not edit; it is rewritten on every launch.",
        f"# Copied from {user_cfg}, minus the keys the harness sets itself.",
    ]
    for line in user_cfg.read_text(encoding="utf-8-sig").splitlines():
        stripped = line.strip()
        if not stripped or stripped.startswith("#"):
            continue
        key, _, value = stripped.partition("=")
        key = key.strip()
        if key in PROFILE_OWNED_CFG_KEYS:
            continue
        if key == "fallback" and not movies and value.split(",", 1)[0].strip() in STARTUP_MOVIE_FALLBACKS:
            continue
        lines.append(stripped)
    (profile.config_dir / "openmw.cfg").write_text("\n".join(lines) + "\n", encoding="utf-8")


def parse_resolution(text):
    """Accepts a name from RESOLUTIONS, or WIDTHxHEIGHT such as 2560x1440."""
    if text in RESOLUTIONS:
        return RESOLUTIONS[text]
    try:
        width, height = text.lower().split("x")
        return int(width), int(height)
    except ValueError:
        raise HarnessError(f"Unknown resolution {text!r}. Use {', '.join(RESOLUTIONS)} or WIDTHxHEIGHT.")


def read_settings_cfg(path):
    """Reads a settings.cfg into {section: {key: value}}, keeping the file's order."""
    sections = {}
    current = None
    for line in path.read_text(encoding="utf-8-sig").splitlines():
        stripped = line.strip()
        if not stripped or stripped.startswith("#"):
            continue
        if stripped.startswith("[") and stripped.endswith("]"):
            current = sections.setdefault(stripped[1:-1].strip(), {})
        elif current is not None and "=" in stripped:
            key, value = stripped.split("=", 1)
            current[key.strip()] = value.strip()
    return sections


def write_settings_cfg(profile, args):
    width, height = parse_resolution(args.resolution)
    sections = {}
    if args.user_settings:
        user_settings = Path(args.user_cfg).parent if args.user_cfg else default_user_cfg().parent
        sections = read_settings_cfg(user_settings / "settings.cfg")

    harness_settings = {
        "Video": {
            "resolution x": width,
            "resolution y": height,
            # 1 is borderless windowed fullscreen, and 2 is windowed mode.
            "window mode": 1 if args.fullscreen else 2,
            "window border": "true",
            "screen": args.screen,
            "minimize on focus loss": "false",
        },
        "General": {
            "screenshot format": "png",
            "notify on saved screenshot": "false",
        },
    }
    if not args.user_settings:
        # Keep test runs light. With the user's settings, keep their frame rate and vsync.
        harness_settings["Video"].update({"framerate limit": 60, "vsync mode": 0})
        # Test runs use the Worker on this computer, or none. With the user's settings, keep their cloud saves.
        harness_settings["Saves"] = {"cloud address": NO_CLOUD_ADDRESS}
    if getattr(args, "cloud", False):
        harness_settings.setdefault("Saves", {})["cloud address"] = CLOUD_SERVICE_ADDRESS
    if args.scale is not None or not args.user_settings:
        harness_settings["GUI"] = {"scaling factor": args.scale if args.scale is not None else 1.0}
    for section, values in harness_settings.items():
        sections.setdefault(section, {}).update(values)
    if getattr(args, "openmw_saves", False):
        # An empty folder of the profile's own stands in for OpenMW's saves, so a run never touches the real ones.
        openmw_saves = profile.data_dir / "openmw-saves"
        shutil.rmtree(openmw_saves, ignore_errors=True)
        openmw_saves.mkdir(parents=True)
        sections.setdefault("Saves", {})["openmw saves folder"] = str(openmw_saves)
    for setting in args.set or []:
        try:
            name, value = setting.split("=", 1)
            section, key = name.split(".", 1)
        except ValueError:
            raise HarnessError(f"--set expects Section.key=value, got {setting!r}")
        sections.setdefault(section.strip(), {})[key.strip()] = value.strip()

    lines = ["# Generated by ui-rework/tools/omw.py. Do not edit; it is rewritten on every launch."]
    for section, values in sections.items():
        lines.append(f"[{section}]")
        for key, value in values.items():
            lines.append(f"{key} = {value}")
    (profile.config_dir / "settings.cfg").write_text("\n".join(lines) + "\n", encoding="utf-8")


def free_port():
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as probe:
        probe.bind(("127.0.0.1", 0))
        return probe.getsockname()[1]


class Connection:
    """One TCP connection to a game's automation server."""

    def __init__(self, port, timeout, profile=None):
        self.sock = socket.create_connection(("127.0.0.1", port), timeout=timeout)
        self.buffer = b""
        self.next_id = 1
        self.profile = profile

    def close(self):
        self.sock.close()

    def read_line(self):
        """Returns the next line, or "" when the game closed the connection. Raises TimeoutError if none arrives
        within the socket timeout."""
        while b"\n" not in self.buffer:
            chunk = self.sock.recv(65536)
            if not chunk:
                return ""
            self.buffer += chunk
        line, self.buffer = self.buffer.split(b"\n", 1)
        return line.decode("utf-8")

    def request(self, message, timeout):
        message = dict(message)
        message.setdefault("id", self.next_id)
        self.next_id += 1
        self.sock.sendall((json.dumps(message) + "\n").encode("utf-8"))
        # Wait in short steps, so that a crash is reported as soon as the dump appears.
        deadline = time.monotonic() + timeout
        self.sock.settimeout(0.5)
        while True:
            try:
                line = self.read_line()
            except TimeoutError:
                crash = self.profile.crash_message() if self.profile else None
                if crash:
                    raise HarnessError(crash)
                if time.monotonic() > deadline:
                    raise HarnessError(f"No reply to {message['cmd']!r} after {timeout} s.")
                continue
            if not line:
                crash = self.profile.crash_message() if self.profile else None
                raise HarnessError(crash or "The game closed the connection.")
            reply = json.loads(line)
            if reply.get("id") == message["id"]:
                return reply


def connect(profile, timeout=5):
    run = profile.read_run()
    if not run or not process_alive(run["pid"]):
        raise HarnessError(f"No game is running for profile {profile.name}. Use 'omw.py launch' first.")
    if not run.get("port"):
        raise HarnessError(f"The game for profile {profile.name} was launched without an automation port.")
    try:
        return Connection(run["port"], timeout, profile)
    except OSError as error:
        raise HarnessError(f"Could not connect to the game on port {run['port']}: {error}")


def read_binary_vdf(data):
    """Parses Steam's binary VDF format, used by shortcuts.vdf, into nested dicts."""
    pos = 0

    def read_cstring():
        nonlocal pos
        end = data.index(b"\0", pos)
        text = data[pos:end].decode("utf-8", errors="replace")
        pos = end + 1
        return text

    def read_map():
        nonlocal pos
        result = {}
        while pos < len(data):
            kind = data[pos]
            pos += 1
            if kind == 0x08:
                return result
            key = read_cstring()
            if kind == 0x00:
                result[key] = read_map()
            elif kind == 0x01:
                result[key] = read_cstring()
            elif kind == 0x02:
                result[key] = int.from_bytes(data[pos:pos + 4], "little")
                pos += 4
            else:
                raise HarnessError(f"Unknown value type {kind} in shortcuts.vdf.")
        return result

    return read_map()


def steam_dir():
    import winreg

    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, r"Software\Valve\Steam") as key:
            return Path(winreg.QueryValueEx(key, "SteamPath")[0])
    except OSError:
        raise HarnessError("Steam doesn't seem to be installed.")


def find_steam_shortcut(binary):
    """Returns the app ID of the non-Steam game shortcut that starts the binary."""
    wanted = os.path.normcase(str(binary))
    for vdf in (steam_dir() / "userdata").glob("*/config/shortcuts.vdf"):
        shortcuts = read_binary_vdf(vdf.read_bytes()).get("shortcuts", {})
        for shortcut in shortcuts.values():
            exe = shortcut.get("Exe") or shortcut.get("exe") or ""
            if os.path.normcase(exe.strip('"')) != wanted:
                continue
            options = shortcut.get("LaunchOptions", "")
            if options.strip() != STEAM_LAUNCH_OPTIONS:
                raise HarnessError(
                    f"The Steam shortcut to {binary} has the launch options {options!r}. "
                    f"Set them to: {STEAM_LAUNCH_OPTIONS}")
            return shortcut.get("appid") or shortcut.get("AppId")
    raise HarnessError(
        f"Steam has no shortcut to {binary}. In Steam, choose Games, Add a Non-Steam Game to My Library, browse to "
        f"that file, and set the shortcut's launch options to: {STEAM_LAUNCH_OPTIONS}")


def point_steam_config_link(profile):
    if STEAM_CONFIG_LINK.exists() or os.path.isjunction(STEAM_CONFIG_LINK):
        if not os.path.isjunction(STEAM_CONFIG_LINK):
            raise HarnessError(f"{STEAM_CONFIG_LINK} should be a directory junction. Delete it and try again.")
        # Removes the junction itself, not the folder it points at.
        os.rmdir(STEAM_CONFIG_LINK)
    import _winapi

    _winapi.CreateJunction(str(profile.config_dir), str(STEAM_CONFIG_LINK))


def append_cfg_options(profile, arguments):
    """Writes command-line options such as ["--start", "Balmora", "--no-grab"] into the profile's openmw.cfg."""
    lines = ["# Options for this launch, which went through Steam and couldn't be passed on the command line."]
    i = 0
    while i < len(arguments):
        key = arguments[i].removeprefix("--")
        if i + 1 < len(arguments) and not arguments[i + 1].startswith("--"):
            value = arguments[i + 1]
            if key in ("user-data", "data-local", "load-savegame"):
                value = f'"{value}"'
            i += 2
        else:
            value = "true"
            i += 1
        lines.append(f"{key}={value}")
    with open(profile.config_dir / "openmw.cfg", "a", encoding="utf-8") as cfg:
        cfg.write("\n".join(lines) + "\n")


def find_steam_process_now():
    script = ("Get-CimInstance Win32_Process -Filter \"Name='openmw.exe'\" | "
              "ForEach-Object { \"$($_.ProcessId) $($_.CommandLine)\" }")
    result = subprocess.run(["powershell", "-NoProfile", "-Command", script], capture_output=True, text=True)
    for line in result.stdout.splitlines():
        pid, _, command_line = line.strip().partition(" ")
        if os.path.normcase(str(STEAM_CONFIG_LINK)) in os.path.normcase(command_line):
            return int(pid)
    return None


def find_steam_process(timeout):
    """Waits for the openmw process that Steam starts with STEAM_LAUNCH_OPTIONS, and returns its pid."""
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        pid = find_steam_process_now()
        if pid:
            return pid
        time.sleep(0.5)
    raise HarnessError(f"Steam didn't start the game within {timeout} s.")


def answered_by_another_game(reply, pid):
    """Whether a ping's reply came from a game other than the one with this process id. A game shows an error box
    and waits when its port is taken, so the game holding the port is the one that answers. Games built before the
    ping reply carried the process id are taken to be the right one."""
    return reply.get("pid") is not None and reply["pid"] != pid


def wait_until_ready(profile, pid, port, timeout):
    """Waits until the automation server answers a ping. Raises PortTaken when another game answers."""
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if not process_alive(pid):
            raise HarnessError(f"The game exited during startup. See {profile.log_file}.")
        crash = profile.crash_message()
        if crash:
            raise HarnessError(crash)
        try:
            connection = Connection(port, timeout=2, profile=profile)
        except OSError:
            time.sleep(0.25)
            continue
        try:
            reply = connection.request({"cmd": "ping"}, timeout=max(1, deadline - time.monotonic()))
            if reply.get("ok"):
                if answered_by_another_game(reply.get("result", {}), pid):
                    raise PortTaken(f"Another game (pid {reply['result']['pid']}) answered on port {port}.")
                return
        finally:
            connection.close()
    raise HarnessError(f"Timed out after {timeout} s waiting for the automation server.")


def parse_value(text):
    """Reads a command-line parameter value as JSON when possible, otherwise as a plain string."""
    try:
        return json.loads(text)
    except ValueError:
        return text


def build_request(words):
    """Turns ["wait", "frames=10"] into {"cmd": "wait", "frames": 10}.

    The game's working folder is the build folder, so a relative "path" parameter is made absolute here. The touch
    command's "path" is a list of points instead, which is left alone.
    """
    if not words:
        raise HarnessError("Missing command name.")
    request = {"cmd": words[0]}
    for word in words[1:]:
        if "=" not in word:
            raise HarnessError(f"Parameters must look like key=value, got {word!r}.")
        key, value = word.split("=", 1)
        is_file = key == "path" and not value.lstrip().startswith("[")
        request[key] = str(Path(value).resolve()) if is_file else parse_value(value)
    return request


def print_reply(reply):
    if reply.get("ok"):
        print(json.dumps(reply.get("result"), indent=2))
    else:
        raise HarnessError(reply.get("error", "the command failed"))


def start_arguments(args):
    if args.save:
        save = Path(args.save)
        if not save.is_absolute():
            save = Path.cwd() / save
        if not save.is_file():
            raise HarnessError(f"Save file {save} does not exist.")
        return ["--load-savegame", str(save)]
    if args.new_game:
        # Starts a new game with character creation.
        return ["--skip-menu", "--new-game"]
    if args.start:
        # Starts a new game in the given cell, skipping character creation.
        return ["--skip-menu", "--start", args.start]
    if args.skip_chargen:
        return ["--skip-menu"]
    return []


def mod_arguments(folders):
    """The openmw arguments that load each mod folder: the folder as a data folder, and each content file in it, such
    as an .omwscripts file. A folder that isn't absolute is relative to the repository."""
    arguments = []
    for folder in folders:
        folder = Path(folder)
        if not folder.is_absolute():
            folder = REPO_ROOT / folder
        content = sorted(path.name for path in folder.iterdir()
                         if path.suffix.lower() in (".omwscripts", ".omwaddon", ".esp", ".esm"))
        if not content:
            raise HarnessError(f"The mod folder {folder} has no content files.")
        arguments += ["--data", str(folder)]
        for name in content:
            arguments += ["--content", name]
    return arguments


def start_game(profile, binary, build_dir, command, args):
    """Starts the game with this command line, directly or through Steam, records it in the profile's run file, and
    returns its process id."""
    if args.steam:
        if args.extra:
            raise HarnessError("--steam can't pass extra arguments to openmw.")
        if find_steam_process_now():
            raise HarnessError("A game that Steam started is still running. Quit it first.")
        app_id = find_steam_shortcut(binary)
        # Everything after the binary and its config options goes into openmw.cfg instead.
        append_cfg_options(profile, command[4:])
        point_steam_config_link(profile)
        os.startfile(f"steam://rungameid/{(app_id << 32) | 0x02000000}")
        pid = find_steam_process(args.timeout)
    else:
        with open(profile.stdout_file, "w", encoding="utf-8") as stdout:
            creation_flags = 0
            if sys.platform == "win32":
                creation_flags = subprocess.CREATE_NEW_PROCESS_GROUP | subprocess.DETACHED_PROCESS
            process = subprocess.Popen(
                command,
                cwd=build_dir,
                stdout=stdout,
                stderr=subprocess.STDOUT,
                stdin=subprocess.DEVNULL,
                creationflags=creation_flags,
            )
        pid = process.pid

    profile.write_run(
        {
            "pid": pid,
            "port": int(command[command.index("--automation-port") + 1]),
            "command": command,
            "resolution": args.resolution,
            "started": time.strftime("%Y-%m-%d %H:%M:%S"),
        }
    )
    return pid


def cmd_launch(args):
    profile = Profile(args.profile)
    run = profile.read_run()
    if run and process_alive(run["pid"]):
        raise HarnessError(f"Profile {profile.name} already has a running game (pid {run['pid']}). Quit it first.")

    build_dir = Path(args.build_dir) if args.build_dir else default_build_dir()
    binary = openmw_binary(build_dir)

    profile.config_dir.mkdir(parents=True, exist_ok=True)
    profile.data_dir.mkdir(parents=True, exist_ok=True)
    if args.fresh:
        for leftover in profile.config_dir.iterdir():
            if leftover.is_file():
                leftover.unlink()
    if profile.crash_dump.is_file():
        profile.crash_dump.unlink()
    write_openmw_cfg(profile, Path(args.user_cfg) if args.user_cfg else default_user_cfg(), args.movies)
    write_settings_cfg(profile, args)

    command = [
        str(binary),
        # Only use the profile's config folder. Without this, the build's own openmw.cfg also
        # pulls in the user's config folder.
        "--replace=config",
        "--config",
        str(profile.config_dir),
        "--user-data",
        str(profile.data_dir),
        "--data-local",
        str(profile.data_dir / "data"),
        "--no-grab",
    ]
    if not args.sound:
        command.append("--no-sound")
    command += start_arguments(args)
    command += mod_arguments(args.mod or [])
    command += args.extra

    # A port that free_port finds can be taken by another game before this one opens it, as when scenarios run side
    # by side. The game then shows an error box, so it is stopped and launched again on another port.
    tries = 3
    for attempt in range(1, tries + 1):
        port = free_port()
        pid = start_game(profile, binary, build_dir, command + ["--automation-port", str(port)], args)
        print(f"Launched {binary.name} (pid {pid}, port {port}) with profile {profile.name} at {args.resolution}.")
        print(f"Log: {profile.log_file}")
        if args.no_wait:
            break
        start = time.monotonic()
        try:
            wait_until_ready(profile, pid, port, args.timeout)
        except PortTaken as error:
            kill_process(pid)
            if args.steam or attempt == tries:
                raise
            print(f"{error} Launching again on another port.")
            continue
        print(f"The automation server answered after {time.monotonic() - start:.1f} s.")
        break
    if args.wait_for:
        wait_for_log(profile, pid, args.wait_for, args.timeout)
        print(f"Saw {args.wait_for!r} in the log.")


def wait_for_log(profile, pid, text, timeout):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if profile.log_file.is_file() and text in profile.log_file.read_text(encoding="utf-8", errors="replace"):
            return
        if not process_alive(pid):
            raise HarnessError(f"The game exited before {text!r} appeared in the log. See {profile.log_file}.")
        time.sleep(0.25)
    raise HarnessError(f"Timed out after {timeout} s waiting for {text!r} in the log.")


def cmd_quit(args):
    profile = Profile(args.profile)
    run = profile.read_run()
    if not run or not process_alive(run["pid"]):
        print(f"No game is running for profile {profile.name}.")
        return

    pid = run["pid"]
    if run.get("port") and not args.kill:
        try:
            connection = connect(profile)
            try:
                connection.request({"cmd": "quit"}, timeout=5)
            finally:
                connection.close()
        except (HarnessError, OSError) as error:
            print(f"Asking the game to quit failed ({error}). Stopping the process instead.")

    deadline = time.monotonic() + args.timeout
    while process_alive(pid) and time.monotonic() < deadline:
        time.sleep(0.1)
    if process_alive(pid):
        kill_process(pid)
        time.sleep(0.5)
        if process_alive(pid):
            raise HarnessError(f"pid {pid} is still running.")
        print(f"Stopped pid {pid}.")
    else:
        print(f"The game (pid {pid}) exited.")


def cmd_send(args):
    profile = Profile(args.profile)
    connection = connect(profile)
    try:
        print_reply(connection.request(build_request(args.words), timeout=args.timeout))
    finally:
        connection.close()


def cmd_screenshot(args):
    profile = Profile(args.profile)
    if args.path:
        path = Path(args.path).resolve()
    else:
        path = profile.root / "shots" / (time.strftime("%Y%m%d-%H%M%S") + ".png")
    request = {"cmd": "screenshot", "path": str(path)}
    if args.scale:
        request["scale"] = args.scale
    if args.crop:
        request["crop"] = args.crop
    connection = connect(profile)
    try:
        if args.settle:
            connection.request({"cmd": "wait", "frames": args.settle}, timeout=args.timeout)
        print_reply(connection.request(request, timeout=args.timeout))
    finally:
        connection.close()


def format_widget(node, depth, lines):
    parts = ["  " * depth + node["type"]]
    if "name" in node:
        parts.append(repr(node["name"]))
    x, y, w, h = node["rect"]
    parts.append(f"[{x},{y} {w}x{h}]")
    if "text" in node:
        text = node["text"].replace("\n", "\\n")
        if len(text) > 80:
            text = text[:77] + "..."
        parts.append(f"text={text!r} {node.get('font', '')}@{node.get('fontHeight', '?')}px")
    if "alpha" in node:
        parts.append(f"alpha={node['alpha']}")
    for flag in ("hidden", "disabled", "keyFocus", "mouseFocus"):
        if node.get(flag):
            parts.append(flag)
    if "layer" in node:
        parts.append(f"layer={node['layer']}")
    if "childCount" in node:
        parts.append(f"(+{node['childCount']} children)")
    lines.append(" ".join(parts))
    for child in node.get("children", []):
        format_widget(child, depth + 1, lines)


def cmd_ui(args):
    profile = Profile(args.profile)
    request = {"cmd": "ui", "hidden": args.hidden}
    if args.root:
        request["root"] = args.root
    if args.depth:
        request["depth"] = args.depth
    connection = connect(profile)
    try:
        reply = connection.request(request, timeout=args.timeout)
    finally:
        connection.close()
    if not reply.get("ok"):
        raise HarnessError(reply.get("error"))
    result = reply["result"]
    if args.json:
        print(json.dumps(result, indent=1))
        return
    print(f"modes: {result.get('modes')}  keyFocus: {result.get('keyFocus')}  mouseFocus: {result.get('mouseFocus')}")
    lines = []
    for widget in result["widgets"]:
        format_widget(widget, 0, lines)
    print("\n".join(lines))


def iter_widgets(node):
    yield node
    for child in node.get("children", []):
        yield from iter_widgets(child)


def find_widget_by_text(dump, text):
    """Returns the last visible widget whose text matches, ignoring case and surrounding space. Later roots are
    usually drawn on top, so the last match is the one a player would see."""
    wanted = text.strip().lower()
    found = None
    for root in dump["widgets"]:
        for node in iter_widgets(root):
            if node.get("text", "").strip().lower() == wanted and not node.get("disabled"):
                found = node
    return found


def find_widget_by_name(dump, name):
    found = None
    for root in dump["widgets"]:
        for node in iter_widgets(root):
            if node.get("name") == name and not node.get("disabled"):
                found = node
    return found


def click_text(connection, text, timeout, by_name=False):
    reply = connection.request({"cmd": "ui"}, timeout=timeout)
    if not reply.get("ok"):
        raise HarnessError(reply.get("error"))
    if by_name:
        widget = find_widget_by_name(reply["result"], text)
        if widget is None:
            raise HarnessError(f"No visible, enabled widget is named {text!r}.")
    else:
        widget = find_widget_by_text(reply["result"], text)
        if widget is None:
            raise HarnessError(f"No visible, enabled widget shows the text {text!r}.")
    x, y, w, h = widget["rect"]
    reply = connection.request({"cmd": "mouse", "action": "click", "x": x + w // 2, "y": y + h // 2}, timeout=timeout)
    if not reply.get("ok"):
        raise HarnessError(reply.get("error"))
    return {"clicked": widget["type"], "text": widget.get("text"), "x": x + w // 2, "y": y + h // 2}


def on_screen(dump, node):
    """Whether any of a widget is inside the game's window. Some screens wait outside it, drawn and ready to slide in,
    such as the Magic screen below the window while the inventory shows. A dump without the window's size counts every
    widget as on the screen."""
    window = dump.get("window")
    if not window:
        return True
    x, y, w, h = node["rect"]
    return x < window["width"] and y < window["height"] and x + w > 0 and y + h > 0


def widgets_with_text(dump, text):
    """The widgets on the screen in a UI dump whose text contains TEXT, ignoring case. A dump has only visible
    widgets."""
    wanted = text.strip().lower()
    return [node for root in dump["widgets"] for node in iter_widgets(root)
            if wanted in node.get("text", "").lower() and on_screen(dump, node)]


def widgets_with_name(dump, name):
    return [node for root in dump["widgets"] for node in iter_widgets(root) if node.get("name") == name]


def comes_after(node, previous):
    """Whether a widget comes after another when reading the screen: lower down, or on the same row and further
    right. Widgets whose tops are less than half the shorter one's height apart are on the same row."""
    x, y, _, h = node["rect"]
    px, py, _, ph = previous["rect"]
    tolerance = min(h, ph) / 2
    if abs(y - py) <= tolerance:
        return x > px
    return y > py


def check_order(dump, texts):
    """Checks that each text is on the screen after the one before it, in reading order. Returns None when it holds,
    or a message saying what was found."""
    previous = None
    for text in texts:
        found = sorted(widgets_with_text(dump, text), key=lambda node: (node["rect"][1], node["rect"][0]))
        if not found:
            return f"{text!r} is not on the screen"
        following = [node for node in found if previous is None or comes_after(node, previous)]
        if not following:
            where = ", ".join(f"{node['rect'][0]},{node['rect'][1]}" for node in found)
            return f"{text!r} is on the screen, at {where}, but not after {previous.get('text', '')!r}"
        previous = following[0]
    return None


def read_log_allowlist(path=LOG_ALLOWLIST):
    """The allow list's regular expressions, without its comments and blank lines."""
    if not path.is_file():
        return []
    return [re.compile(line.strip()) for line in path.read_text(encoding="utf-8").splitlines()
            if line.strip() and not line.strip().startswith("#")]


def log_errors(lines, allowlist, expected=()):
    """The lines of a log that are errors, leaving out those that the allow list or an expected text matches."""
    return [line for line in lines if LOG_ERROR_PATTERN.search(line)
            and not any(pattern.search(line) for pattern in allowlist)
            and not any(text in line for text in expected)]


class LogWatch:
    """Reads the lines a running game adds to its openmw.log, from where the watch started."""

    def __init__(self, path, from_start=False):
        self.path = path
        self.offset = 0 if from_start or not path.is_file() else path.stat().st_size
        self.allowlist = read_log_allowlist()
        # Texts of errors that the scenario expects, with expect-log.
        self.expected = []

    def new_lines(self):
        if not self.path.is_file():
            return []
        with open(self.path, "rb") as file:
            file.seek(self.offset)
            return file.read().decode("utf-8", errors="replace").splitlines()

    def errors(self):
        return log_errors(self.new_lines(), self.allowlist, self.expected)


def golden_lines(dump):
    """A UI dump reduced to what shouldn't change by accident: each widget's depth, type, name and text. Positions,
    sizes, fonts, fading and focus are left out. Widgets with the same parent are sorted, since some, such as those
    that Lua scripts draw, come in a different order from run to run."""

    def describe(node, depth):
        parts = [node["type"]]
        if "name" in node:
            parts.append(repr(node["name"]))
        if node.get("text"):
            parts.append(repr(node["text"]))
        children = sorted((describe(child, depth + 1) for child in node.get("children", [])))
        return ["  " * depth + " ".join(parts)] + [line for child in children for line in child]

    roots = sorted(describe(root, 0) for root in dump["widgets"])
    return [line for root in roots for line in root]


def golden_line(connection, words, timeout, golden_dir, update):
    """Compares the UI with the stored copy named by the line, or stores it when updating. Returns a message when they
    differ, or None."""
    if len(words) != 2:
        raise HarnessError("golden takes one name")
    if golden_dir is None:
        raise HarnessError("golden needs a folder for the stored copies, which only scenarios have")
    reply = connection.request({"cmd": "ui"}, timeout=timeout)
    if not reply.get("ok"):
        raise HarnessError(reply.get("error"))
    lines = golden_lines(reply["result"])
    path = golden_dir / f"{words[1]}.txt"
    if update:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text("\n".join(lines) + "\n", encoding="utf-8")
        return None
    if not path.is_file():
        return f"there is no stored copy at {path}. Run the scenario with --update-golden to store one."
    stored = path.read_text(encoding="utf-8").splitlines()
    if stored == lines:
        return None
    diff = list(difflib.unified_diff(stored, lines, "stored", "now", n=1, lineterm=""))
    return "the UI differs from the stored copy:\n" + "\n".join(diff[:30])


def find_save(data_dir, pattern):
    """The one file in the profile's data folder that matches a pattern such as "saves/*/Quicksave.omwsave", where *
    matches one name. Save file names come from the save's description, so a scenario rarely knows them exactly."""
    found = sorted(data_dir.glob(pattern))
    if len(found) != 1:
        raise HarnessError(f"{len(found)} files in {data_dir} match {pattern!r}, not one")
    return found[0]


def file_line(words, data_dir):
    """Runs expect-file or expect-no-file, which check for files in the profile's data folder, or remove-files, which
    deletes them. Returns a message when a check fails, or None. Other lines give False."""
    command = words[0]
    if command not in ("expect-file", "expect-no-file", "remove-files"):
        return False
    if len(words) != 2:
        raise HarnessError(f"{command} takes one pattern")
    if data_dir is None:
        raise HarnessError(f"{command} needs the profile's data folder")
    found = sorted(data_dir.glob(words[1]))
    if command == "remove-files":
        for path in found:
            if path.is_file():
                path.unlink()
        return None
    if command == "expect-file" and not found:
        return f"no file in {data_dir} matches {words[1]!r}"
    if command == "expect-no-file" and found:
        return f"{found[0]} matches {words[1]!r}"
    return None


def save_line(words, data_dir):
    """Runs one of the scenario lines that read or change save files. Returns a message when a check fails, or None.
    Lines that aren't about saves give False."""
    command = words[0]
    counts = {"save-format": 2, "save-has-record": 2, "save-no-record": 2, "save-strip": 3, "save-set-format": 2}
    if command not in counts:
        return False
    if len(words) != counts[command] + 1:
        raise HarnessError(f"{command} takes {counts[command]} argument(s)")
    if data_dir is None:
        raise HarnessError(f"{command} needs the profile's data folder")
    path = find_save(data_dir, words[1])
    data = path.read_bytes()
    try:
        if command == "save-format":
            version = savefile.format_version(data)
            return None if version == int(words[2]) else f"{path.name} is at format {version}"
        if command in ("save-has-record", "save-no-record"):
            has = any(name == words[2] for name, _, _ in savefile.records(data))
            if has != (command == "save-has-record"):
                return f"{path.name} {'has no' if not has else 'has a'} {words[2]} record"
            return None
        if command == "save-strip":
            out = data_dir / words[3]
            out.parent.mkdir(parents=True, exist_ok=True)
            out.write_bytes(savefile.strip(data, words[2]))
            return None
        path.write_bytes(savefile.set_format_version(data, int(words[2])))
        return None
    except savefile.SaveFileError as error:
        raise HarnessError(f"{path}: {error}")


def lua_output(reply):
    """The text a lua command printed, without the empty line its output ends with."""
    return "\n".join(line for line in reply.get("output", []) if line).strip()


def check_line(connection, words, timeout, log=None):
    """Runs one of the scenario lines that check the game, and returns a message when the check fails, or None. Lines
    that aren't checks give False."""
    command = words[0]

    def request(**fields):
        reply = connection.request(fields, timeout=timeout)
        if not reply.get("ok"):
            raise HarnessError(reply.get("error"))
        return reply["result"]

    def need(count):
        if len(words) != count + 1:
            raise HarnessError(f"{command} takes {count} argument(s); quote text with spaces")

    if command in ("expect-text", "expect-no-text"):
        need(1)
        found = widgets_with_text(request(cmd="ui"), words[1])
        if command == "expect-text" and not found:
            return f"no visible widget shows {words[1]!r}"
        if command == "expect-no-text" and found:
            return f"a visible {found[0]['type']} shows {found[0].get('text')!r}"
        return None
    if command in ("expect-name", "expect-no-name"):
        need(1)
        found = widgets_with_name(request(cmd="ui"), words[1])
        if command == "expect-name" and not found:
            return f"no visible widget is named {words[1]!r}"
        if command == "expect-no-name" and found:
            return f"a visible {found[0]['type']} is named {words[1]!r}"
        return None
    if command == "expect-size":
        limits = {}
        for word in words[2:]:
            key, _, value = word.partition("=")
            if key not in ("min-width", "max-width") or not value.isdigit():
                raise HarnessError(f"expect-size takes min-width=N and max-width=N, got {word!r}")
            limits[key] = int(value)
        if len(words) < 3:
            raise HarnessError("expect-size takes a name, then min-width=N, max-width=N or both")
        found = widgets_with_name(request(cmd="ui"), words[1])
        if not found:
            return f"no visible widget is named {words[1]!r}"
        width = found[0]["rect"][2]
        if width < limits.get("min-width", width):
            return f"{words[1]} is {width} pixels wide, less than {limits['min-width']}"
        if width > limits.get("max-width", width):
            return f"{words[1]} is {width} pixels wide, more than {limits['max-width']}"
        return None
    if command == "expect-focus":
        need(1)
        focus = request(cmd="ui").get("keyFocus")
        return None if focus == words[1] else f"the key focus is on {focus or 'nothing'}"
    if command == "expect-order":
        if len(words) < 3:
            raise HarnessError("expect-order takes two or more texts")
        return check_order(request(cmd="ui"), words[1:])
    if command in ("expect-cursor", "expect-no-cursor"):
        need(0)
        shown = request(cmd="state").get("cursor")
        if shown != (command == "expect-cursor"):
            return "the mouse pointer is " + ("shown" if shown else "hidden")
        return None
    if command in ("expect-mode", "expect-no-mode", "expect-state"):
        need(0 if command == "expect-no-mode" else 1)
        state = request(cmd="state")
        modes = state.get("modes") or []
        if command == "expect-mode" and (not modes or modes[-1] != words[1]):
            return f"the open modes are {modes}"
        if command == "expect-no-mode" and modes:
            return f"the open modes are {modes}"
        if command == "expect-state" and state.get("state") != words[1]:
            return f"the game is in the state {state.get('state')!r}"
        return None
    if command == "expect-lua":
        if len(words) not in (3, 4):
            raise HarnessError("expect-lua takes code, a value and optionally context=NAME")
        fields = {"cmd": "lua", "code": words[1]}
        if len(words) == 4:
            key, _, value = words[3].partition("=")
            if key != "context":
                raise HarnessError("expect-lua's third argument must be context=NAME")
            fields["context"] = value
        output = lua_output(request(**fields))
        return None if output == words[2] else f"the code printed {output!r}"
    if command == "expect-quest-review":
        need(1)
        folder = Path(words[1])
        if not folder.is_absolute():
            folder = REPO_ROOT / folder
        report = connection.request({"cmd": "quest-review-check", "path": str(folder)}, timeout=max(timeout, 120))
        if not report.get("ok"):
            raise HarnessError(report.get("error"))
        report = report["result"]
        lines = []
        for change in report["changes"]:
            lines.append(f"{change['quest']} stage {change['stage']}: the record says {change['expected']}, the "
                         f"markers show {change['actual']}")
        lines += report["problems"]
        lines += [f"{entry} changes nothing" for entry in report["withoutEffect"]]
        if report["records"] == 0:
            lines.append(f"no review records in {folder}")
        return "\n    ".join([f"{len(lines)} problem(s) in the quest review:"] + lines) if lines else None
    if command in ("expect-marker", "expect-no-marker"):
        if len(words) < 2:
            raise HarnessError(f"{command} takes a target and optionally quest=ID, map=local or map=world, "
                               "optional=yes or optional=no, newquest=yes or newquest=no, on=map, and label=TEXT")
        options = {}
        for word in words[2:]:
            key, _, value = word.partition("=")
            if key not in ("quest", "map", "optional", "newquest", "on", "label") or not value:
                raise HarnessError(f"{command} takes quest=ID, map=local or map=world, optional=yes or optional=no, "
                                   f"newquest=yes or newquest=no, on=map, and label=TEXT, not {word!r}")
            # A label keeps its case, since it is the text the map shows.
            options[key] = value if key == "label" else value.lower()
        for key in ("optional", "newquest"):
            if options.get(key, "yes") not in ("yes", "no"):
                raise HarnessError(f"{command}'s {key}= must be yes or no")
        if options.get("on", "map") != "map":
            raise HarnessError(f"{command}'s on= can only be map")
        markers = request(cmd="quest-markers")
        lists = [options["map"]] if "map" in options else ["local", "world"]
        if "on" in options:
            # The map window's markers, which are every quest's while it shows them all.
            lists = ["map" + name.capitalize() for name in lists]
        target = words[1].lower()
        found = [marker for name in lists for marker in markers.get(name, [])
                 if target in (marker["target"].lower(), marker["targetCell"].lower())
                 and options.get("quest", marker["quest"].lower()) == marker["quest"].lower()
                 and ("optional" not in options or marker["optional"] == (options["optional"] == "yes"))
                 and ("newquest" not in options or marker["newQuest"] == (options["newquest"] == "yes"))
                 and ("label" not in options or marker["label"] == options["label"])]
        if command == "expect-marker" and not found:
            if "label" in options:
                labels = sorted({marker["label"] for name in lists for marker in markers.get(name, [])
                                 if target in (marker["target"].lower(), marker["targetCell"].lower())})
                return f"no marker for {words[1]!r} is labelled {options['label']!r}; its labels are {labels}"
            shown = sorted({marker["target"] or marker["targetCell"] for name in lists for marker in markers.get(name, [])})
            return f"no marker is for {words[1]!r}; the markers are for {shown}"
        if command == "expect-no-marker" and found:
            return f"a marker of {found[0]['quest'] or 'a new quest'!r} is for {words[1]!r}"
        return None
    if command in ("expect-log", "expect-log-clean"):
        need(1 if command == "expect-log" else 0)
        if log is None:
            raise HarnessError(f"{command} needs the game's log, which only scenarios watch")
        if command == "expect-log":
            if not any(words[1] in line for line in log.new_lines()):
                return f"the log has no line with {words[1]!r}"
            log.expected.append(words[1])
            return None
        errors = log.errors()
        return f"the log has errors: {errors[:3]}" if errors else None
    if command == "wait-no-mode":
        if len(words) not in (1, 2):
            raise HarnessError("wait-no-mode takes optionally timeout=SECONDS")
        limit = float(words[1].partition("=")[2]) if len(words) == 2 else 10.0
        deadline = time.monotonic() + limit
        while True:
            modes = request(cmd="state").get("modes") or []
            if not modes:
                return None
            if time.monotonic() > deadline:
                return f"the menus didn't close within {limit:g} s: the open modes are {modes}"
            request(cmd="wait", frames=5)
    if command in ("wait-text", "wait-mode"):
        if len(words) not in (2, 3):
            raise HarnessError(f"{command} takes one argument and optionally timeout=SECONDS")
        limit = float(words[2].partition("=")[2]) if len(words) == 3 else 10.0
        deadline = time.monotonic() + limit
        while True:
            if command == "wait-text":
                if widgets_with_text(request(cmd="ui"), words[1]):
                    return None
            else:
                modes = request(cmd="state").get("modes") or []
                if modes and modes[-1] == words[1]:
                    return None
            if time.monotonic() > deadline:
                return f"{words[1]!r} didn't show within {limit:g} s"
            request(cmd="wait", frames=5)
    return False


def take_shot(connection, out_dir, name, timeout, scale=None):
    """Saves a screenshot and a text UI dump side by side."""
    out_dir.mkdir(parents=True, exist_ok=True)
    connection.request({"cmd": "wait", "frames": 2}, timeout=timeout)
    request = {"cmd": "screenshot", "path": str((out_dir / f"{name}.png").resolve())}
    if scale:
        request["scale"] = scale
    reply = connection.request(request, timeout=timeout)
    if not reply.get("ok"):
        raise HarnessError(reply.get("error"))
    reply = connection.request({"cmd": "ui"}, timeout=timeout)
    if not reply.get("ok"):
        raise HarnessError(reply.get("error"))
    result = reply["result"]
    lines = [f"modes: {result.get('modes')}  keyFocus: {result.get('keyFocus')}  mouseFocus: {result.get('mouseFocus')}"]
    for widget in result["widgets"]:
        format_widget(widget, 0, lines)
    (out_dir / f"{name}.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    return out_dir / f"{name}.png"


def run_lines(connection, lines, source, timeout, out_dir=None, verbose=False, log=None, data_dir=None,
              golden_dir=None, update_golden=False):
    """Runs script lines against a running game. Besides server commands, a script can use:

    click-text TEXT   click the visible widget that shows TEXT
    click-name NAME   click the visible widget with this name, as the UI dump shows it
    shot NAME         save NAME.png and NAME.txt (a UI dump) in the output folder

    and the checks that check_line runs, such as expect-text. A failed check stops the script.
    """
    shots = []
    for number, line in lines:
        words = shlex.split(line, comments=True)
        if not words:
            continue
        where = f"{source}:{number}: {line.strip()}"
        if words[0] in ("click-text", "click-name"):
            if len(words) != 2:
                raise HarnessError(f"{where}: {words[0]} takes one argument; quote text with spaces")
            try:
                result = click_text(connection, words[1], timeout, by_name=words[0] == "click-name")
            except HarnessError as error:
                raise HarnessError(f"{where}: {error}")
        elif words[0] == "shot":
            if len(words) != 2 or out_dir is None:
                raise HarnessError(f"{where}: shot takes one name, and needs an output folder")
            shots.append(take_shot(connection, out_dir, words[1], timeout))
            result = str(shots[-1])
        elif words[0] == "golden":
            try:
                failure = golden_line(connection, words, timeout, golden_dir, update_golden)
            except HarnessError as error:
                raise HarnessError(f"{where}: {error}")
            if failure:
                raise HarnessError(f"{where}: {failure}")
            result = "ok"
        elif words[0].startswith("save-") or words[0] in ("expect-file", "expect-no-file", "remove-files"):
            try:
                failure = file_line(words, data_dir)
                if failure is False:
                    failure = save_line(words, data_dir)
            except HarnessError as error:
                raise HarnessError(f"{where}: {error}")
            if failure is False:
                raise HarnessError(f"{where}: unknown save line {words[0]!r}")
            if failure:
                raise HarnessError(f"{where}: {failure}")
            result = "ok"
        elif words[0].startswith(("expect-", "wait-")):
            try:
                failure = check_line(connection, words, timeout, log)
            except HarnessError as error:
                raise HarnessError(f"{where}: {error}")
            if failure is False:
                raise HarnessError(f"{where}: unknown check {words[0]!r}")
            if failure:
                raise HarnessError(f"{where}: {failure}")
            result = "ok"
        else:
            reply = connection.request(build_request(words), timeout=timeout)
            if not reply.get("ok"):
                raise HarnessError(f"{where}: {reply.get('error')}")
            result = reply.get("result")
        if verbose:
            print(f"{number}: {line.strip()} -> {json.dumps(result)}")
    return shots


def cmd_run(args):
    """Runs a file of commands, one per line, and stops at the first failure."""
    profile = Profile(args.profile)
    script = Path(args.script)
    lines = list(enumerate(script.read_text(encoding="utf-8").splitlines(), start=1))
    out_dir = Path(args.out) if args.out else profile.root / "shots"
    connection = connect(profile)
    try:
        run_lines(connection, lines, script, args.timeout, out_dir, args.verbose,
                  data_dir=profile.data_dir)
    finally:
        connection.close()


def cmd_click_text(args):
    profile = Profile(args.profile)
    connection = connect(profile)
    try:
        print(json.dumps(click_text(connection, args.text, args.timeout, by_name=args.name)))
    finally:
        connection.close()


def scenario_path(name):
    path = SCENARIOS_DIR / f"{name}.txt"
    if not path.is_file():
        known = ", ".join(sorted(p.stem for p in SCENARIOS_DIR.glob("*.txt")))
        raise HarnessError(f"No scenario named {name!r}. Known scenarios: {known}")
    return path


class CloudService:
    """The cloud saves Worker from cloudsaves/, run on this computer with Wrangler and a bucket of its own, for the
    scenarios whose launch lines say --cloud. Each run starts with an empty bucket."""

    def __init__(self):
        self.process = None
        self.log = None
        self.folder = AUTOMATION_DIR / "cloud-service"

    def start(self, timeout=60):
        project = REPO_ROOT / "cloudsaves"
        wrangler = project / "node_modules" / "wrangler" / "bin" / "wrangler.js"
        node = shutil.which("node")
        if node is None or not wrangler.is_file():
            raise HarnessError("Cloud scenarios need Node.js and cloudsaves/node_modules. Run npm install in "
                               "cloudsaves/ first.")
        # Each run gets an empty bucket of its own, in a new folder.
        shutil.rmtree(self.folder, ignore_errors=True)
        self.folder.mkdir(parents=True, exist_ok=True)
        state = self.folder / f"state-{os.getpid()}-{time.time_ns()}"
        self.log = open(self.folder / "wrangler.log", "w", encoding="utf-8")
        self.process = subprocess.Popen(
            [node, str(wrangler), "dev", "--ip", "127.0.0.1", "--port", str(CLOUD_SERVICE_PORT), "--persist-to",
             str(state), "--show-interactive-dev-session=false"],
            cwd=project, stdout=self.log, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL,
            start_new_session=sys.platform != "win32")
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if self.process.poll() is not None:
                raise HarnessError(f"The cloud saves Worker stopped as it started. See {self.folder / 'wrangler.log'}.")
            try:
                with socket.create_connection(("127.0.0.1", CLOUD_SERVICE_PORT), timeout=1):
                    return
            except OSError:
                time.sleep(0.5)
        self.stop()
        raise HarnessError(f"The cloud saves Worker didn't start in {timeout} s. See {self.folder / 'wrangler.log'}.")

    def stop(self):
        if self.process is not None and self.process.poll() is None:
            # Wrangler runs the Worker in a process of its own, which must stop too.
            if sys.platform == "win32":
                subprocess.run(["taskkill", "/PID", str(self.process.pid), "/T", "/F"], capture_output=True)
            else:
                os.killpg(self.process.pid, 15)
            self.process.wait(timeout=10)
        if self.log is not None:
            self.log.close()
            self.log = None
        # The next scenario's Worker needs the port.
        deadline = time.monotonic() + 10
        while time.monotonic() < deadline:
            try:
                with socket.create_connection(("127.0.0.1", CLOUD_SERVICE_PORT), timeout=0.5):
                    time.sleep(0.2)
            except OSError:
                return


def scenario_lines(path):
    """A scenario's lines that aren't blank or comments, with their line numbers."""
    return [(n, l) for n, l in enumerate(path.read_text(encoding="utf-8").splitlines(), start=1)
            if l.strip() and not l.strip().startswith("#")]


def scenario_uses_cloud(lines):
    """Whether any of a scenario's launch lines says --cloud. Those scenarios run the cloud saves Worker at a fixed
    port, so two of them can't run at once."""
    for _, line in lines:
        words = shlex.split(line, comments=True)
        if words and words[0] in ("launch", "relaunch") and "--cloud" in words:
            return True
    return False


def side_by_side_jobs(runs):
    """Groups scenario runs into jobs that can run side by side. Each job is a list of runs to make one after another.
    The runs that use the cloud saves Worker go in one job, first, since they take turns with its port and so take
    longest together. Each other run is a job of its own. A run is (name, resolution, uses_cloud)."""
    cloud = [run for run in runs if run[2]]
    return ([cloud] if cloud else []) + [[run] for run in runs if not run[2]]


def scenario_resolutions(lines):
    """The resolutions a scenario runs at, which a "resolutions" line before its launch line names, or None when it
    runs at any. A scenario that touches the screen at fixed points only works at the resolution it was written for.
    """
    if lines and lines[0][1].split()[0] == "resolutions":
        return lines[0][1].split()[1:]
    return None


def run_scenario(parser, name, resolution, args):
    """Launches the game as the scenario's first line says, runs the rest of the scenario, and quits. A relaunch line
    quits the game and launches it again with that line's options, in the same profile. Returns the screenshots it
    took."""
    path = scenario_path(name)
    lines = scenario_lines(path)
    if scenario_resolutions(lines) is not None:
        lines = lines[1:]
    if not lines or not lines[0][1].strip().startswith("launch"):
        raise HarnessError(f"{path}: the first command must be a launch line")
    # Each part of the scenario runs in one launch of the game.
    parts = []
    for number, line in lines:
        words = shlex.split(line, comments=True)
        if words[0] in ("launch", "relaunch"):
            parts.append((words[1:], []))
        else:
            parts[-1][1].append((number, line))

    profile_name = f"scenario-{name}"
    out_dir = OUTPUT_DIR / name / f"{resolution}-x{args.scale:g}"
    if out_dir.is_dir():
        shutil.rmtree(out_dir)

    start = time.monotonic()
    # Saves from an earlier run would change what the save screens show, so each run starts without them.
    for folder in ("saves", "backups"):
        shutil.rmtree(Profile(profile_name).data_dir / folder, ignore_errors=True)
    cloud = CloudService() if any("--cloud" in words for words, _ in parts) else None
    if cloud is not None:
        cloud.start()
    try:
        shots = run_parts(parser, name, resolution, args, path, parts, profile_name, out_dir)
    finally:
        if cloud is not None:
            cloud.stop()
    print(f"{name} at {resolution}: {len(shots)} shots in {time.monotonic() - start:.1f} s -> {out_dir}")
    return shots


def run_parts(parser, name, resolution, args, path, parts, profile_name, out_dir):
    """Runs each part of a scenario in a launch of the game of its own, and returns the screenshots taken."""
    shots = []
    for index, (launch_words, part_lines) in enumerate(parts):
        launch_args = parser.parse_args(["launch", *launch_words, "-p", profile_name, "-r", resolution,
                                         "--scale", str(args.scale)] + (["--fresh"] if args.fresh and not index else []))
        cmd_launch(launch_args)
        profile = Profile(profile_name)
        # The game starts a new log each time it starts, so errors while it starts count too.
        log = LogWatch(profile.config_dir / "openmw.log", from_start=True)
        last = index == len(parts) - 1
        try:
            connection = connect(profile)
            try:
                shots += run_lines(connection, part_lines, path, args.timeout, out_dir, args.verbose, log,
                                   profile.data_dir, GOLDEN_DIR / name / f"{resolution}-x{args.scale:g}",
                                   args.update_golden)
                errors = log.errors()
                if errors:
                    raise HarnessError(f"{path}: the game logged errors: {errors[:3]}")
            finally:
                connection.close()
        finally:
            if not (args.keep and last):
                quit_args = argparse.Namespace(profile=profile_name, timeout=10, kill=False)
                cmd_quit(quit_args)
    return shots


def cmd_scenario(args, parser):
    names = args.names
    if names == ["all"]:
        names = sorted(p.stem for p in SCENARIOS_DIR.glob("*.txt"))
    resolutions = list(RESOLUTIONS) if args.resolution == ["all"] else args.resolution
    runs = []
    for name in names:
        lines = scenario_lines(scenario_path(name))
        only = scenario_resolutions(lines)
        for resolution in resolutions:
            if only is not None and resolution not in only:
                print(f"Skipped {name} at {resolution}: it only runs at {', '.join(only)}.")
                continue
            runs.append((name, resolution, scenario_uses_cloud(lines)))
    if args.jobs > 1:
        if args.keep:
            raise HarnessError("--keep needs the scenarios to run one at a time, without --jobs.")
        failures = run_side_by_side(runs, args)
    else:
        failures = []
        for name, resolution, _ in runs:
            try:
                run_scenario(parser, name, resolution, args)
            except HarnessError as error:
                failures.append(f"{name} at {resolution}: {error}")
                print(f"FAILED {name} at {resolution}: {error}", file=sys.stderr)
                if args.keep:
                    raise
    # A run that is one of several side by side leaves the gallery to the omw.py that started it, since another run
    # may be deleting its own shots meanwhile.
    if not args.no_gallery:
        write_gallery()
        print(f"Gallery: {OUTPUT_DIR / 'index.html'}")
    if failures:
        for failure in failures if args.jobs > 1 else ():
            print(f"FAILED {failure}", file=sys.stderr)
        raise HarnessError(f"{len(failures)} scenario run(s) failed.")


def run_side_by_side(runs, args):
    """Runs scenarios in up to args.jobs games at once, each run in an omw.py process of its own. Prints each run's
    output in one piece when it ends, and returns a line for each run that failed."""
    # Each run's output is printed whole, so runs that end together don't mix their lines.
    sys.stdout.reconfigure(errors="replace")
    options = ["--scale", str(args.scale), "--timeout", str(args.timeout), "--no-gallery"]
    options += ["--fresh"] * args.fresh + ["--update-golden"] * args.update_golden + ["--verbose"] * args.verbose
    environment = dict(os.environ, PYTHONIOENCODING="utf-8")

    def run_job(job):
        results = []
        for name, resolution, _ in job:
            result = subprocess.run([sys.executable, str(Path(__file__).resolve()), "scenario", name, "-r", resolution,
                                     *options], cwd=REPO_ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                    env=environment, encoding="utf-8", errors="replace")
            results.append((name, resolution, result.returncode, result.stdout))
        return results

    failures = []
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for future in as_completed([pool.submit(run_job, job) for job in side_by_side_jobs(runs)]):
            for name, resolution, returncode, output in future.result():
                print(output, end="", flush=True)
                if returncode != 0:
                    reason = next((line for line in reversed(output.splitlines()) if line.startswith("FAILED ")),
                                  f"FAILED {name} at {resolution}: it stopped with exit code {returncode}")
                    failures.append(reason[len("FAILED "):])
    return failures


def write_gallery():
    """Writes .automation/out/index.html, which shows every saved shot grouped by scenario and resolution."""
    if not OUTPUT_DIR.is_dir():
        return
    parts = ["<!doctype html><meta charset='utf-8'><title>Scenario shots</title>",
             "<style>body{font-family:sans-serif;background:#222;color:#ddd;margin:16px}"
             "img{max-width:100%;border:1px solid #555}figure{display:inline-block;margin:8px;max-width:640px}"
             "a{color:#9cf}</style>"]
    for scenario in sorted(p for p in OUTPUT_DIR.iterdir() if p.is_dir()):
        parts.append(f"<h2>{scenario.name}</h2>")
        for variant in sorted(p for p in scenario.iterdir() if p.is_dir()):
            parts.append(f"<h3>{variant.name}</h3>")
            for image in sorted(variant.glob("*.png")):
                rel = image.relative_to(OUTPUT_DIR).as_posix()
                dump = image.with_suffix(".txt").relative_to(OUTPUT_DIR).as_posix()
                parts.append(f"<figure><img src='{rel}' loading='lazy'><figcaption>{image.stem} "
                             f"(<a href='{dump}'>UI dump</a>)</figcaption></figure>")
    (OUTPUT_DIR / "index.html").write_text("\n".join(parts), encoding="utf-8")


def cmd_status(args):
    profiles = [Profile(args.profile)] if args.profile else [
        Profile(p.name) for p in sorted(PROFILES_DIR.iterdir()) if p.is_dir()
    ] if PROFILES_DIR.is_dir() else []
    if not profiles:
        print("No profiles.")
    for profile in profiles:
        run = profile.read_run()
        if run and process_alive(run["pid"]):
            print(f"{profile.name}: running, pid {run['pid']}, {run['resolution']}, started {run['started']}")
        else:
            print(f"{profile.name}: not running")


def cmd_log(args):
    profile = Profile(args.profile)
    if not profile.log_file.is_file():
        raise HarnessError(f"{profile.log_file} does not exist.")
    lines = profile.log_file.read_text(encoding="utf-8", errors="replace").splitlines()
    if args.errors:
        lines = [line for line in lines if "[E]" in line or "[W]" in line or "rror" in line]
    for line in lines[-args.lines :]:
        print(line)


def find_cdb():
    for root in (os.environ.get("ProgramFiles(x86)"), os.environ.get("ProgramFiles")):
        if root:
            path = Path(root) / "Windows Kits" / "10" / "Debuggers" / "x64" / "cdb.exe"
            if path.is_file():
                return path
    return None


def cmd_stack(args):
    """Prints the call stack of the crash in the profile's crash dump."""
    profile = Profile(args.profile)
    if not profile.crash_dump.is_file():
        raise HarnessError(f"There is no crash dump at {profile.crash_dump}.")
    cdb = find_cdb()
    if cdb is None:
        raise HarnessError("cdb.exe was not found. It comes with the Windows SDK debugging tools.")
    run = profile.read_run() or {}
    binary_dir = Path(run["command"][0]).parent if run.get("command") else default_build_dir()
    result = subprocess.run(
        [str(cdb), "-z", str(profile.crash_dump), "-y", str(binary_dir), "-c", f".ecxr; kn {args.frames}; q"],
        capture_output=True,
        text=True,
        errors="replace",
    )
    # Keep the exception context and the stack, and drop cdb's banner and module loading noise.
    printing = False
    for line in result.stdout.splitlines():
        if "Reading initial command" in line:
            printing = True
            continue
        if line.startswith("quit:"):
            break
        if printing and line.strip():
            print(line)


def cmd_clean(args):
    profile = Profile(args.profile)
    run = profile.read_run()
    if run and process_alive(run["pid"]):
        raise HarnessError(f"Profile {profile.name} has a running game. Quit it first.")
    if profile.root.is_dir():
        shutil.rmtree(profile.root)
    print(f"Removed {profile.root}.")


def build_parser():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="command", required=True)

    def add_profile(p):
        p.add_argument("--profile", "-p", default=os.environ.get("OMW_PROFILE", "default"),
                       help="profile name; each running game needs its own (default: $OMW_PROFILE or 'default')")

    p = sub.add_parser("launch", help="start the game in an isolated profile")
    add_profile(p)
    p.add_argument("--resolution", "-r", default="deck",
                   help=f"{', '.join(RESOLUTIONS)}, or WIDTHxHEIGHT such as 2560x1440 (default deck)")
    p.add_argument("--fullscreen", action="store_true",
                   help="borderless fullscreen on the chosen screen; the resolution should match that screen")
    p.add_argument("--user-settings", action="store_true",
                   help="start from the user's own settings.cfg, then apply the harness's window settings")
    p.add_argument("--scale", type=float, help="GUI scaling factor (default 1.0, or the user's with --user-settings)")
    p.add_argument("--screen", type=int, default=int(os.environ.get("OMW_SCREEN", "1")),
                   help="SDL display index for the window (default: $OMW_SCREEN or 1)")
    p.add_argument("--set", action="append", metavar="Section.key=value", help="extra setting; repeatable")
    p.add_argument("--openmw-saves", action="store_true",
                   help="use an empty folder in the profile, data/openmw-saves, as OpenMW's saves folder")
    p.add_argument("--cloud", action="store_true",
                   help=f"point cloud saves at the Worker run on this computer, at {CLOUD_SERVICE_ADDRESS}; a "
                        "scenario that uses this starts the Worker itself")
    start = p.add_mutually_exclusive_group()
    start.add_argument("--save", help="load this save file")
    start.add_argument("--new-game", action="store_true", help="start a new game with character creation")
    start.add_argument("--skip-chargen", action="store_true", help="start a new game without character creation")
    start.add_argument("--start", metavar="CELL", help="start a new game in this cell, without character creation")
    p.add_argument("--mod", action="append", metavar="FOLDER",
                   help="load the mod in this folder, relative to the repository, with its content files; repeatable")
    p.add_argument("--sound", action="store_true", help="leave sound on")
    p.add_argument("--movies", action="store_true", help="play the startup and new-game movies")
    p.add_argument("--steam", action="store_true",
                   help="start the game through Steam, for Steam Input; needs a non-Steam game shortcut to the "
                        f"openmw binary, with the launch options {STEAM_LAUNCH_OPTIONS}")
    p.add_argument("--fresh", action="store_true", help="delete the profile's leftover config files first")
    p.add_argument("--no-wait", action="store_true", help="don't wait for the automation server to answer")
    p.add_argument("--wait-for", metavar="TEXT", help="also wait until this text appears in openmw.log")
    p.add_argument("--timeout", type=float, default=120)
    p.add_argument("--build-dir", help="folder holding the openmw binary (default: $OMW_BUILD_DIR or the MSVC build)")
    p.add_argument("--user-cfg", help="openmw.cfg that lists the game data (default: $OMW_USER_CFG or the user's)")
    p.add_argument("extra", nargs="*", help="extra arguments passed to openmw after --")
    p.set_defaults(func=cmd_launch)

    p = sub.add_parser("quit", help="ask the game to quit, and stop the process if it doesn't")
    add_profile(p)
    p.add_argument("--timeout", type=float, default=10)
    p.add_argument("--kill", action="store_true", help="stop the process without asking")
    p.set_defaults(func=cmd_quit)

    p = sub.add_parser("send", help="send one command, such as 'send wait frames=10'. 'send' can be left out.")
    add_profile(p)
    p.add_argument("--timeout", type=float, default=60, help="seconds to wait for the reply")
    p.add_argument("words", nargs="+", metavar="WORD", help="the command name, then key=value parameters")
    p.set_defaults(func=cmd_send)

    p = sub.add_parser("screenshot", help="capture the next frame, including the UI")
    add_profile(p)
    p.add_argument("path", nargs="?", help="output file (default: shots/<time>.png in the profile folder)")
    p.add_argument("--scale", type=float, help="shrink the image by this factor, such as 0.5")
    p.add_argument("--crop", type=int, nargs=4, metavar=("X", "Y", "W", "H"), help="window pixels from the top left")
    p.add_argument("--settle", type=int, default=2, help="frames to wait before capturing (default 2)")
    p.add_argument("--timeout", type=float, default=60)
    p.set_defaults(func=cmd_screenshot)

    p = sub.add_parser("ui", help="print the widget tree as indented text")
    add_profile(p)
    p.add_argument("--hidden", action="store_true", help="include hidden widgets")
    p.add_argument("--root", help="only the subtrees of widgets with this name")
    p.add_argument("--depth", type=int, help="levels below each root to show")
    p.add_argument("--json", action="store_true", help="print the raw JSON")
    p.add_argument("--timeout", type=float, default=60)
    p.set_defaults(func=cmd_ui)

    p = sub.add_parser("run", help="run a file of commands, one per line, against a running game")
    add_profile(p)
    p.add_argument("script")
    p.add_argument("--out", help="folder for 'shot' lines (default: shots/ in the profile folder)")
    p.add_argument("--timeout", type=float, default=60, help="seconds to wait for each reply")
    p.add_argument("--verbose", "-v", action="store_true", help="print each command's result")
    p.set_defaults(func=cmd_run)

    p = sub.add_parser("click-text", help="click the visible widget that shows this text")
    add_profile(p)
    p.add_argument("text")
    p.add_argument("--name", action="store_true", help="match the widget's name instead of its text")
    p.add_argument("--timeout", type=float, default=60)
    p.set_defaults(func=cmd_click_text)

    p = sub.add_parser("scenario", help="launch, run and quit scenarios from ui-rework/scenarios/")
    p.add_argument("names", nargs="+", help="scenario names, or 'all'")
    p.add_argument("--resolution", "-r", nargs="+", default=["deck"],
                   help=f"one or more of {', '.join(RESOLUTIONS)}, or 'all' (default deck)")
    p.add_argument("--scale", type=float, default=1.0, help="GUI scaling factor (default 1.0)")
    p.add_argument("--fresh", action="store_true", help="delete leftover profile config files first")
    p.add_argument("--keep", action="store_true", help="leave the game running, and stop at the first failure")
    p.add_argument("--update-golden", action="store_true",
                   help="store the UI for each golden line, instead of comparing it with the stored copy")
    p.add_argument("--timeout", type=float, default=60, help="seconds to wait for each reply")
    p.add_argument("--verbose", "-v", action="store_true", help="print each command's result")
    p.add_argument("--jobs", "-j", type=int, default=1,
                   help="how many games to run at once, each running one scenario (default 1). Scenarios that use "
                        "the cloud saves Worker still run one at a time.")
    p.add_argument("--no-gallery", action="store_true", help=argparse.SUPPRESS)
    p.set_defaults(func=cmd_scenario)

    p = sub.add_parser("status", help="show which profiles have a running game")
    p.add_argument("--profile", "-p")
    p.set_defaults(func=cmd_status)

    p = sub.add_parser("log", help="print the end of the game's log")
    add_profile(p)
    p.add_argument("--lines", "-n", type=int, default=40)
    p.add_argument("--errors", action="store_true", help="only warnings and errors")
    p.set_defaults(func=cmd_log)

    p = sub.add_parser("stack", help="print the call stack from the profile's crash dump")
    add_profile(p)
    p.add_argument("--frames", type=int, default=30)
    p.set_defaults(func=cmd_stack)

    p = sub.add_parser("clean", help="delete a profile folder")
    add_profile(p)
    p.set_defaults(func=cmd_clean)

    return parser


def main(argv=None):
    parser = build_parser()
    argv = sys.argv[1:] if argv is None else list(argv)
    subcommands = next(a for a in parser._actions if isinstance(a, argparse._SubParsersAction)).choices
    # "omw.py state" is short for "omw.py send state".
    if argv and not argv[0].startswith("-") and argv[0] not in subcommands:
        argv.insert(0, "send")
    if argv and argv[0] == "send":
        # argparse can't take options between the command words, as in "send wait -p review frames=60", so move
        # them to the front.
        options, words = [], []
        rest = argv[1:]
        while rest:
            word = rest.pop(0)
            if word in ("-p", "--profile", "--timeout") and rest:
                options += [word, rest.pop(0)]
            else:
                words.append(word)
        argv = ["send", *options, *words]
    args = parser.parse_args(argv)
    try:
        if args.func is cmd_scenario:
            cmd_scenario(args, parser)
        else:
            args.func(args)
    except HarnessError as error:
        print(f"error: {error}", file=sys.stderr)
        sys.exit(1)


if __name__ == "__main__":
    main()
