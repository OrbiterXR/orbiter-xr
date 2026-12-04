-- Copyright (c) 2026 Douglas Beachy
-- SPDX-License-Identifier: MIT

local function log(line)
	oapi.dbg_out(line)
	oapi.write_log(line)
end

local function check(condition, message)
	if condition then
		return
	end
	error(message)
end

local function almost_equal(actual, expected, tolerance)
	return math.abs(actual - expected) <= (tolerance or 0.000001)
end

local function run_test()
	log("=== XRSound 4.1 Lua binding tests ===")

	local vesselInterface = vessel.get_focusinterface()
	check(vesselInterface ~= nil, "focus vessel is available")
	local sound = xrsound.create_instance(vesselInterface)
	check(sound:is_present(), "XRSound module is loaded for the focus vessel")
	check(math.floor(sound:get_version() * 100 + 0.5) >= 410, "XRSound 4.1 or newer is loaded")

	check(DefaultSoundID.RCSClosePlusX ~= nil and DefaultSoundID.RCSCloseMinusZ ~= nil, "RCSClose sound constants are exported")
	check(VolumeType.Music ~= nil and Setting.SilenceOfSpace ~= nil, "volume and setting constants are exported")
	check(MusicOrder.Random == 1 and MusicPlay.Space == 1, "music setting constants are exported")

	local defaultMain = sound:get_defaultvolume(VolumeType.Main)
	check(type(defaultMain) == "number", "get_defaultvolume returns a number")
	check(sound:set_volume(VolumeType.Main, 0.8), "set_volume accepts a valid level")
	check(almost_equal(sound:get_volume(VolumeType.Main), 0.8), "get_volume returns the float level within tolerance")
	check(almost_equal(sound:get_defaultvolume(VolumeType.Main), defaultMain), "set_volume leaves the configured default unchanged")
	check(sound:set_volume(VolumeType.Main, defaultMain), "restore the active Main level")

	check(sound:set_volume(VolumeType.Main + 0.5, 0.5) == false, "fractional volume type is an invalid value")
	check(sound:get_volume(VolumeType.Main + 0.5) == nil, "fractional getter type returns nil")
	check(sound:set_volume(999, 0.5) == false, "unknown volume type is an invalid value")
	check(sound:get_volume(999) == nil, "unknown getter type returns nil")
	local ok = pcall(function() sound:set_volume(nil, 0.5) end)
	check(not ok, "nil volume type raises Lua's normal argument error")
	ok = pcall(function() sound:set_volume(VolumeType.Main, nil) end)
	check(not ok, "nil level raises Lua's normal argument error")

	check(sound:set_setting(Setting.SilenceOfSpace, true), "boolean settings accept true")
	local defaultSilence = sound:get_defaultsetting(Setting.SilenceOfSpace)
	check(type(defaultSilence) == "number" and (defaultSilence == 0 or defaultSilence == 1), "boolean default reads back as numeric 0 or 1")
	local boolSetting = sound:get_setting(Setting.SilenceOfSpace)
	check(type(boolSetting) == "number" and boolSetting == 1, "true setting reads back as numeric 1")
	check(boolSetting ~= 0, "numeric boolean readback can be checked explicitly")
	check(sound:set_setting(Setting.SilenceOfSpace, false), "boolean settings accept false")
	boolSetting = sound:get_setting(Setting.SilenceOfSpace)
	check(type(boolSetting) == "number" and boolSetting == 0, "false setting reads back as numeric 0")
	check(sound:set_setting(999, true) == false, "unknown setting is an invalid value")
	check(sound:get_setting(Setting.SilenceOfSpace + 0.5) == nil, "fractional setting type returns nil")
	local defaultThrusterIndexes = sound:get_defaultsetting(Setting.CustomEnginesThrusterIndexes)
	check(type(defaultThrusterIndexes) == "string", "string setting default reads back as a string")
	check(sound:set_setting(Setting.CustomEnginesThrusterIndexes, ""), "string settings accept a string")
	check(sound:get_setting(Setting.CustomEnginesThrusterIndexes) == "", "string setting reads back as a string")
	check(sound:set_setting(Setting.CustomEnginesThrusterIndexes, defaultThrusterIndexes), "restore the configured string setting")
	ok = pcall(function() sound:get_setting(nil) end)
	check(not ok, "nil setting type raises Lua's normal argument error")
	ok = pcall(function() sound:set_setting(Setting.SilenceOfSpace, {}) end)
	check(not ok, "wrong setting value type raises Lua's normal argument error")

	local soundID = 25000
	local soundFile = "XRSound/Default/Wheel Chirp.wav"
	check(sound:load_wav(soundID, soundFile, PlaybackType.Global), "load client sound")
	check(sound:set_playbacktype(soundID, PlaybackType.Radio), "set client sound playback override")
	check(sound:get_playbacktype(soundID) == PlaybackType.Radio, "read client sound playback override")
	check(type(sound:get_duration(soundID)) == "number", "get_duration measures a loaded sound")
	check(sound:load_wav(soundID, soundFile, PlaybackType.Global), "reload the same file into the same ID")
	check(sound:get_playbacktype(soundID) == PlaybackType.Global, "same-ID load clears the client sound override")

	check(sound:set_soundvolume(soundID, 0.8), "set client sound volume")
	check(almost_equal(sound:get_soundvolume(soundID), 0.8), "client sound volume readback uses float tolerance")
	check(sound:set_soundvolume(soundID, 1.1) == false, "set_soundvolume rejects values above 1")
	check(almost_equal(sound:get_soundvolume(soundID), 0.8), "rejected volume leaves the stored value unchanged")
	check(sound:play_wav(soundID, false, 0.2), "play_wav accepts an explicit volume")
	check(almost_equal(sound:get_soundvolume(soundID), 0.2), "explicit PlayWav volume becomes the stored value")
	check(sound:play_wav(soundID), "omitted PlayWav volume uses the stored value")
	check(almost_equal(sound:get_soundvolume(soundID), 0.2), "omitted PlayWav volume preserves stored readback")
	local effective = sound:get_effectivevolume(soundID)
	local customLevel = sound:get_volume(VolumeType.Custom)
	local mainLevel = sound:get_volume(VolumeType.Main)
	check(type(effective) == "number" and almost_equal(effective, 0.2 * customLevel * mainLevel, 0.001), "get_effectivevolume includes Custom and Main levels")
	sound:stop_wav(soundID)
	check(sound:get_effectivevolume(soundID) == nil, "get_effectivevolume returns nil for a stopped sound")

	check(sound:load_wav(soundID + 1, soundFile, 99) == false, "load_wav rejects an invalid playback type value")
	check(sound:load_wav(soundID + 1.5, soundFile, PlaybackType.Global) == false, "load_wav rejects a fractional sound ID value")
	check(sound:play_wav(soundID + 1) == false, "play_wav returns false for an unloaded ID")
	check(sound:play_wav(soundID + 0.5) == false, "play_wav rejects a fractional sound ID value")
	ok = pcall(function() sound:play_wav(nil) end)
	check(not ok, "nil play_wav ID raises Lua's normal argument error")
	ok = pcall(function() sound:load_wav({}, soundFile, PlaybackType.Global) end)
	check(not ok, "wrong load_wav ID type raises Lua's normal argument error")

end

local ok, message = pcall(run_test)
if ok then
	log("=== XRSound 4.1 Lua binding tests passed ===")
	oapi.exit(0)
else
	log("=== XRSound 4.1 Lua binding tests failed ===")
	log(tostring(message))
	oapi.exit(1)
end
