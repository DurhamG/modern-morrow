// Clicking a screenshot opens it large on a dark background, with the text of its card beneath as a caption.
// A click or tap on the right half of the picture shows the next screenshot on the page, and on the left half the
// previous one. A click on the space to either side, the arrow keys and a swipe do the same. Escape, the close button
// or a click above or below the picture closes it.
(() => {
    const shots = [...document.querySelectorAll("main img")];
    if (shots.length === 0)
        return;

    // A picture in a card takes the card's heading and text. Any other picture takes the heading and summary at the
    // top of its part of the page.
    function captionFor(img) {
        const card = img.closest(".feature");
        if (card)
            return { title: card.querySelector("h3")?.textContent, text: card.querySelector("p")?.textContent };
        let head = img.closest("section")?.previousElementSibling;
        while (head && !head.matches(".section-head"))
            head = head.previousElementSibling;
        return { title: head?.querySelector("h2")?.textContent, text: head?.querySelector("p")?.textContent };
    }

    const viewer = document.createElement("dialog");
    viewer.className = "viewer";
    viewer.setAttribute("aria-label", "Screenshot");
    viewer.innerHTML = `
        <button class="viewer-close" type="button" aria-label="Close">&times;</button>
        <figure>
          <div class="viewer-frame">
            <img alt="" draggable="false">
            <button class="viewer-prev" type="button" aria-label="Previous screenshot"><span>&lsaquo;</span></button>
            <button class="viewer-next" type="button" aria-label="Next screenshot"><span>&rsaquo;</span></button>
          </div>
          <figcaption>
            <p class="viewer-count"></p>
            <h3></h3>
            <p class="viewer-text"></p>
          </figcaption>
        </figure>`;
    document.body.append(viewer);

    const figure = viewer.querySelector("figure");
    const frame = viewer.querySelector(".viewer-frame");
    const picture = viewer.querySelector(".viewer-frame img");
    const caption = viewer.querySelector("figcaption");
    let index = 0;

    // Every picture is scaled to fill the room it has, so small ones come out as large as the rest. Usually the
    // caption is beneath the picture, as wide as it, and the picture gets whatever height the caption leaves. On a
    // short, wide screen, such as a phone held sideways, style.css puts the caption beside the picture instead, and the
    // picture gets the full height.
    function fit() {
        // The small copy on the page is the same file, and its size is known before the large one loads.
        const shot = shots[index];
        const width = shot.naturalWidth || picture.naturalWidth;
        const height = shot.naturalHeight || picture.naturalHeight;
        const style = getComputedStyle(viewer);
        const room = viewer.clientHeight - parseFloat(style.paddingTop) - parseFloat(style.paddingBottom);
        const beside = getComputedStyle(figure).flexDirection === "row";
        caption.style.width = "";
        // The caption's height depends on its width, which follows the picture's, so this takes two passes.
        for (let pass = 0; pass < 2; ++pass) {
            const roomWide = beside ? figure.clientWidth - caption.offsetWidth : figure.clientWidth;
            const roomHigh = beside ? room : Math.max(120, room - caption.offsetHeight - 12);
            const scale = width && height ? Math.min(roomWide / width, roomHigh / height) : 0;
            picture.style.width = scale ? `${Math.floor(width * scale)}px` : "";
            picture.style.height = scale ? `${Math.floor(height * scale)}px` : "";
            if (!beside)
                caption.style.width = `${Math.max(picture.offsetWidth, Math.min(320, figure.clientWidth))}px`;
        }
    }

    function show(i) {
        index = (i + shots.length) % shots.length;
        const shot = shots[index];
        const { title, text } = captionFor(shot);
        picture.src = shot.currentSrc || shot.src;
        picture.alt = shot.alt;
        viewer.querySelector(".viewer-count").textContent = `${index + 1} of ${shots.length}`;
        viewer.querySelector("h3").textContent = title ?? "";
        viewer.querySelector(".viewer-text").textContent = text ?? "";
        fit();
        // The neighbours load now, so moving to them doesn't wait.
        for (const near of [shots[(index + 1) % shots.length], shots[(index - 1 + shots.length) % shots.length]])
            new Image().src = near.src;
    }

    function open(i) {
        viewer.showModal();
        show(i);
    }

    picture.addEventListener("load", fit);
    window.addEventListener("resize", () => viewer.open && fit());

    shots.forEach((shot, i) => {
        shot.tabIndex = 0;
        shot.setAttribute("role", "button");
        shot.classList.add("zoomable");
        shot.addEventListener("click", () => open(i));
        shot.addEventListener("keydown", (event) => {
            if (event.key === "Enter" || event.key === " ") {
                event.preventDefault();
                open(i);
            }
        });
    });

    // A swipe across the picture moves the same way the finger went, and the tap that ends it doesn't count.
    let swipeStart = null;
    let swiped = false;
    frame.addEventListener("pointerdown", (event) => {
        swipeStart = event.clientX;
        swiped = false;
    });
    frame.addEventListener("pointerup", (event) => {
        if (swipeStart === null)
            return;
        const distance = event.clientX - swipeStart;
        swipeStart = null;
        if (Math.abs(distance) > 50) {
            swiped = true;
            show(index + (distance < 0 ? 1 : -1));
        }
    });

    viewer.querySelector(".viewer-prev").addEventListener("click", () => swiped || show(index - 1));
    viewer.querySelector(".viewer-next").addEventListener("click", () => swiped || show(index + 1));
    viewer.querySelector(".viewer-close").addEventListener("click", () => viewer.close());
    // A click on the dark space to the left or right of the picture moves as the picture's halves do, so a picture
    // narrower than the one before doesn't close the viewer under a click meant for it. A click above or below the
    // picture closes it.
    viewer.addEventListener("click", (event) => {
        if (event.target !== viewer && event.target !== figure)
            return;
        const box = frame.getBoundingClientRect();
        if (event.clientX > box.right)
            show(index + 1);
        else if (event.clientX < box.left)
            show(index - 1);
        else
            viewer.close();
    });
    viewer.addEventListener("keydown", (event) => {
        if (event.key === "ArrowRight")
            show(index + 1);
        else if (event.key === "ArrowLeft")
            show(index - 1);
    });
    viewer.addEventListener("close", () => shots[index].focus({ preventScroll: true }));
})();
