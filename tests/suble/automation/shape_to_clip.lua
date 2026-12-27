-- Does what Shapery's ": Shapery macros :/Shape to clip" does to a drawing: a \clip of its own shape, moved to its \pos
script_name = "Shape to clip"
script_description = "For the tests"
script_author = "Suble"
script_version = "1"
aegisub.register_macro("Shape to clip", "Clips each drawing to itself", function(subs, sel)
	for _, i in ipairs(sel) do
		local l = subs[i]
		local x, y = l.text:match("\\pos%(([%d.-]+),([%d.-]+)%)")
		local shape = l.text:match("}([^{]*)$")
		if x and shape then
			local moved = shape:gsub("([%d.-]+) ([%d.-]+)", function(a, b) return (tonumber(a) + x) .. " " .. (tonumber(b) + y) end)
			l.text = l.text:gsub("}", "\\clip(" .. moved .. ")}", 1)
			subs[i] = l
		end
	end
	return sel
end)
