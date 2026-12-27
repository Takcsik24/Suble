-- Suble's tests: a library a script loads with ffi.load stays loaded after the script is closed, as
-- DependencyControl loads libcurl (qt_shell_test.h)
script_name = "FFI load"
local ffi = require "ffi"
local loaded = pcall(ffi.load, "libcurl.so.4")
-- what ffi.load cannot load is still the script's error to catch
local missing, err = pcall(ffi.load, "no-such-library-for-suble")
aegisub.register_macro("Loaded", "", function() end, function()
	return true, tostring(loaded) .. " " .. tostring(missing) .. " " .. tostring(type(err) == "string")
end)
