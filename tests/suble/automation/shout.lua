-- Suble's tests: a macro to give a hotkey to (qt_shell_test.h hotkeysRunMacros)
script_name = "Shout"
aegisub.register_macro("Shout", "Make the selected lines loud", function(subs, sel)
	for _, i in ipairs(sel) do
		local line = subs[i]
		line.text = line.text:upper()
		subs[i] = line
	end
	aegisub.set_undo_point("shout")
end)
