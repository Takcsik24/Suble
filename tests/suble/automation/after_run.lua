-- Suble's tests: what a script can reach after a run, as DependencyControl's finalizers do when its
-- locks are closed with the script (qt_shell_test.h)
script_name = "After run"
local keep = {}
aegisub.register_macro("Leave a finalizer", "", function(subs, sel)
	aegisub.log("logging during the run\n")
	local out = aegisub.decode_path("?script/after_run.txt")
	-- a userdata whose finalizer runs as the script is closed
	local p = newproxy(true)
	getmetatable(p).__gc = function()
		local f = io.open(out, "w")
		f:write(tostring(aegisub.log), " ", tostring(aegisub.dialog), " ", tostring(aegisub.file_name()))
		f:close()
	end
	keep[#keep + 1] = p
end, function(subs, sel)
	-- outside a run: no log and no dialog, as before the first run; the document is the one asking
	return true, tostring(aegisub.log) .. " " .. tostring(aegisub.dialog) .. " " .. tostring(aegisub.file_name())
end)
