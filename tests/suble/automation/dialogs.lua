-- Suble's tests: aegisub.dialog.display with every kind of control (qt_shell_test.h)
local function report(subs, sel, btn, res)
	local l = subs[sel[1]]
	l.text = string.format("%s|%s|%d|%s|%s|%s|%s|%s|%s", tostring(btn), res.e, res.i, tostring(res.f),
		tostring(res.c), res.d, res.col, res.cola, (res.t:gsub("\n", "/")))   -- a line cannot hold a newline
	subs[sel[1]] = l
end
local controls = {
	{class = "label", label = "Tall label", x = 0, y = 0, height = 3},
	{class = "edit", name = "e", value = "start", x = 1, y = 0, hint = "an edit"},
	{class = "intedit", name = "i", value = 5, min = 0, max = 10, x = 1, y = 1},
	{class = "floatedit", name = "f", value = 1.5, x = 1, y = 2},
	{class = "checkbox", name = "c", label = "Check", value = false, x = 0, y = 3},
	{class = "dropdown", name = "d", items = {"one", "two"}, value = "one", x = 1, y = 3},
	{class = "color", name = "col", value = "&H0000FF&", x = 0, y = 4},
	{class = "coloralpha", name = "cola", value = "&H44332211&", x = 1, y = 4},   -- libaegisub reads alpha in the ASS form
	{class = "textbox", name = "t", text = "a\nb", x = 0, y = 5, width = 2, height = 2},
}
aegisub.register_macro("Plain", "", function(subs, sel)
	local btn, res = aegisub.dialog.display(controls)
	report(subs, sel, btn, res)
end)
aegisub.register_macro("Own buttons", "", function(subs, sel)
	local btn, res = aegisub.dialog.display(controls, {"Apply", "Close it"})
	report(subs, sel, btn, res)
end)
aegisub.register_macro("Ids", "", function(subs, sel)
	local btn, res = aegisub.dialog.display(controls, {"Go", "Stop"}, {ok = "Go", cancel = "Stop"})
	report(subs, sel, btn, res)
end)
