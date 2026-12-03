script_name = "Subbl headless test macros"
script_description = "Macros used to test the headless Automation host"
script_author = "Subbl spike"
script_version = "1"

function uppercase(subs, sel, active)
	for i = 1, #subs do
		local line = subs[i]
		if line.class == "dialogue" then
			line.text = line.text:upper()
			subs[i] = line
		end
	end
	aegisub.set_undo_point("Uppercase")
	return sel
end

-- Reports what the aegisub.* functions return when there is no video, audio or timecodes
function probe(subs, sel, active)
	for i = 1, #subs do
		local line = subs[i]
		if line.class == "dialogue" then
			line.effect = table.concat({
				"probe",
				tostring(aegisub.video_size()),
				tostring(aegisub.frame_from_ms(1000)),
				tostring(aegisub.get_audio_selection()),
				tostring(aegisub.file_name()),
				tostring(#sel) .. "sel",
				tostring(active),
			}, "|")
			subs[i] = line
			break
		end
	end
	return sel
end

aegisub.register_macro("Uppercase", "Uppercases dialogue text", uppercase)
aegisub.register_macro("Probe", "Reports API results without video or audio", probe)
