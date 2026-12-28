-- Suble's tests: export filters, with and without a config function (qt_shell_test.h)
script_name = "Filters"
aegisub.register_filter("Prefix", "Puts a word before each line", 100,
	function(subs, config)
		for i = 1, #subs do
			if subs[i].class == "dialogue" then
				local l = subs[i]
				l.text = config.word .. l.text
				subs[i] = l
			end
		end
	end,
	function(subs, config)
		return {
			{class = "label", label = "Word", x = 0, y = 0},
			{class = "edit", name = "word", value = "Hey ", x = 1, y = 0},
		}
	end)
-- the same name again: the chain makes it "Prefix (1)", as Aegisub's does
aegisub.register_filter("Prefix", "Same name again", 50, function(subs) end)
aegisub.register_filter("Fail", "Throws", -100, function() error("filter broke") end)
