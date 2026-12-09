-- Stands in for a mod with a menu of its own, such as a hotkeys mod. Pressing K asks for the Interface mode with none
-- of its windows, which shows the mouse pointer, and shows a box that counts its clicks. Leaving the mode hides it.
local ui = require('openmw.ui')
local util = require('openmw.util')
local input = require('openmw.input')
local async = require('openmw.async')
local I = require('openmw.interfaces')

local element = nil
local clicks = 0

local function label()
    return 'Mod menu clicked ' .. clicks .. ' times'
end

local function close()
    if element then
        element:destroy()
        element = nil
    end
end

local function open()
    clicks = 0
    element = ui.create {
        layer = 'Windows',
        type = ui.TYPE.Container,
        template = I.MWUI.templates.boxSolid,
        props = { relativePosition = util.vector2(0.5, 0.5), anchor = util.vector2(0.5, 0.5) },
        content = ui.content {
            {
                name = 'button',
                type = ui.TYPE.Text,
                template = I.MWUI.templates.textNormal,
                props = { text = label(), textSize = 40 },
                events = {
                    mouseClick = async:callback(function()
                        clicks = clicks + 1
                        element.layout.content.button.props.text = label()
                        element:update()
                    end),
                },
            },
        },
    }
end

return {
    engineHandlers = {
        onKeyPress = function(key)
            if key.code == input.KEY.K and not element then
                I.UI.setMode('Interface', { windows = {} })
                open()
            end
        end,
    },
    eventHandlers = {
        UiModeChanged = function(data)
            if data.newMode == nil then
                close()
            end
        end,
    },
}
