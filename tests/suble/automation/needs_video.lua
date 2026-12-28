-- Like ASSWipe: a macro that can't run without a video says why in its validation
script_name = "Needs video"
script_description = "For the tests"
script_author = "Suble"
script_version = "1"
aegisub.register_macro("Needs video", "Does nothing without a video", function() end, function()
	if aegisub.project_properties().video_file == "" then
		return false, "A video must be loaded to run Needs video."
	end
	return true
end)
