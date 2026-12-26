-- Smoke test: nier.settings (menu values follow the script, bad cards rejected) and nier.motion without a game.
local values = { enabled = true, distance = 1.0, side = "right", count = 2, changed = "" }
local ok, err = pcall(nier.settings.add, {
    title = "Smoke settings",
    subtitle = "smoke test",
    values = values,
    save = "zz_smoke_settings",
    on_change = function(key, value)
        nier.log("SMOKETEST settings change", key, value, "table =", values[key])
    end,
    options = {
        { type = "switch", key = "enabled", name = "Enabled", info = "100% tooltip" },
        { type = "slider", key = "distance", name = "Distance", min = 0.5, max = 2, step = 0.1, unit = "%" },
        { type = "choice", key = "side", name = "Side", choices = { "left", "right" } },
        { type = "stepper", key = "count", name = "Count", steps = { 1, 2, 5 } },
        { type = "button", name = "Run", run = function() nier.log("SMOKETEST settings button") end },
    },
})
nier.log("SMOKETEST settings add =", ok, err)

local function rejected(card)
    return not pcall(nier.settings.add, card)
end
nier.log("SMOKETEST settings bad cards rejected =",
    rejected({ title = "x" }),
    rejected({ title = "x", options = {} }),
    rejected({ title = "x", options = { { type = "nope", key = "a", name = "A" } } }),
    rejected({ title = "x", values = {}, options = { { type = "switch", key = "a", name = "A" } } }),
    rejected({ title = "Smoke settings", values = { a = true }, options = { { type = "switch", key = "a", name = "A" } } }))

-- A script changing its own table is saved too.
local ticks, changed_at = 0, nil
nier.on_frame(function()
    ticks = ticks + 1
    if ticks == 2 then
        values.count = 5
        changed_at = nier.time()
    elseif changed_at and nier.time() - changed_at > 0.7 then -- saved 0.5 s after the last change
        changed_at = nil
        local saved = { count = 0 }
        nier.config.load("zz_smoke_settings", saved)
        nier.log("SMOKETEST settings saved count =", saved.count)
        nier.log("SMOKETEST category speed =", nier.game.get_category_speed(nier.enums.speed.ENEMY),
            "unavailable rejected =", not pcall(nier.game.set_category_speed, nier.enums.speed.ENEMY, 0.5))
    end
end)

local file, load_error = nier.motion.load("does_not_exist.mot")
nier.log("SMOKETEST motion load =", file, type(load_error))
local path = nier.data_dir() .. "/zz_smoke.mot"
local f = assert(io.open(path, "wb"))
f:write("mot\0", string.pack("<I4I2I2I4I4I4", 0x20120405, 0, 61, 0x2C, 0, 0), "pl0000_0009", string.rep("\0", 9))
f:close()
file = nier.motion.load("zz_smoke.mot")
nier.log("SMOKETEST motion file =", file and file.name, file and file.frames)
nier.motion.replace("pl0000_0009", file)
nier.motion.replace("pl0000_0000", "0010")
nier.log("SMOKETEST motion rules =", nier.motion.status().rules, nier.motion.restore("PL0000_0000"), nier.motion.restore("pl0000_0000"),
    nier.motion.status().rules, "bad args rejected =", not pcall(nier.motion.replace, "0009", "0010"),
    not pcall(nier.motion.replace, "pl0000_0009", "xyz"))
os.remove(path)

local cam = nier.camera
cam.set_fov(60)
cam.set_distance(5)
cam.set_position(1, 2, 3)
cam.set_look_at(0, 0, 0)
cam.set_rotation(0.1, 7)
cam.set_frozen(true)
nier.log("SMOKETEST camera overrides frozen =", cam.is_frozen(), "bad args rejected =", not pcall(cam.set_fov, 500),
    not pcall(cam.set_distance, 0 / 0), not pcall(cam.set_position, 0 / 0, 0, 0), not pcall(cam.set_rotation, 3, 0))
cam.clear_fov()
cam.clear_distance()
cam.clear_position()
cam.clear_look_at()
cam.clear_rotation()
cam.set_frozen(false)
nier.log("SMOKETEST camera overrides cleared =", not cam.is_frozen(), "flag confirmed =", nier.enums.flag.EVENT.confirmed,
    nier.enums.flag.STOP_UI.confirmed)
