note
	description: "Test application for SIMPLE_AUDIO"
	author: "Larry Rix"

class
	TEST_APP

create
	make

feature {NONE} -- Initialization

	make
			-- Run the tests.
		do
			print ("Running SIMPLE_AUDIO tests...%N%N")
			passed := 0
			failed := 0

			run_lib_tests

			print ("%N========================%N")
			print ("Results: " + passed.out + " passed, " + failed.out + " failed%N")

			if failed > 0 then
				print ("TESTS FAILED%N")
			else
				print ("ALL TESTS PASSED%N")
			end
		end

feature {NONE} -- Test Runners

	run_lib_tests
		do
			create lib_tests
			run_test (agent lib_tests.test_initialization, "test_initialization")
			run_test (agent lib_tests.test_output_device_enumeration, "test_output_device_enumeration")
			run_test (agent lib_tests.test_input_device_enumeration, "test_input_device_enumeration")
			run_test (agent lib_tests.test_default_output_device, "test_default_output_device")
			run_test (agent lib_tests.test_default_input_device, "test_default_input_device")
			run_test (agent lib_tests.test_device_properties, "test_device_properties")
			run_test (agent lib_tests.test_device_count, "test_device_count")
			run_test (agent lib_tests.test_refresh, "test_refresh")
			run_test (agent lib_tests.test_buffer_creation, "test_buffer_creation")
			run_test (agent lib_tests.test_buffer_8bit, "test_buffer_8bit")
			run_test (agent lib_tests.test_buffer_24bit, "test_buffer_24bit")
			run_test (agent lib_tests.test_buffer_32bit, "test_buffer_32bit")
			run_test (agent lib_tests.test_buffer_sample_access, "test_buffer_sample_access")
			run_test (agent lib_tests.test_buffer_clear, "test_buffer_clear")
			run_test (agent lib_tests.test_buffer_sine_wave, "test_buffer_sine_wave")
			run_test (agent lib_tests.test_empty_device, "test_empty_device")
			run_test (agent lib_tests.test_empty_buffer, "test_empty_buffer")
			run_test (agent lib_tests.test_mp3_decodes_to_the_tone_it_holds, "test_mp3_decodes_to_the_tone_it_holds")
			run_test (agent lib_tests.test_mp3_float_decode_is_exact, "test_mp3_float_decode_is_exact")
			run_test (agent lib_tests.test_mp3_seek_equals_one_shot_decode, "test_mp3_seek_equals_one_shot_decode")
			run_test (agent lib_tests.test_mp3_opens_a_non_ascii_path, "test_mp3_opens_a_non_ascii_path")
			run_test (agent lib_tests.test_mp3_named_files_that_are_not_mp3, "test_mp3_named_files_that_are_not_mp3")
			run_test (agent lib_tests.test_a_file_streams_into_a_sink, "test_a_file_streams_into_a_sink")
			run_test (agent lib_tests.test_scan21_play_starts_the_device_with_sound_queued, "test_scan21_play_starts_the_device_with_sound_queued")
			run_test (agent lib_tests.test_scan21_seek_forgets_what_the_device_held, "test_scan21_seek_forgets_what_the_device_held")
			run_test (agent lib_tests.test_scan21_a_device_that_will_not_start_says_so, "test_scan21_a_device_that_will_not_start_says_so")
			run_test (agent lib_tests.test_float_decode_round_trip, "test_float_decode_round_trip")
			run_test (agent lib_tests.test_float_wav_keeps_samples_over_one, "test_float_wav_keeps_samples_over_one")
			run_test (agent lib_tests.test_end_of_stream_is_not_an_error, "test_end_of_stream_is_not_an_error")
			run_test (agent lib_tests.test_wav_buffer_with_bad_chunk_sizes_is_invalid_not_a_crash, "test_wav_buffer_with_bad_chunk_sizes_is_invalid_not_a_crash")
			run_test (agent lib_tests.test_play_position_advances_while_playing, "test_play_position_advances_while_playing")
			run_test (agent lib_tests.test_stream_opens_at_the_callers_rate, "test_stream_opens_at_the_callers_rate")
			run_test (agent lib_tests.test_mp4_sound_decodes_to_its_tone, "test_mp4_sound_decodes_to_its_tone")
			run_test (agent lib_tests.test_mp4_seek_equals_one_shot_decode, "test_mp4_seek_equals_one_shot_decode")
		end

feature {NONE} -- Test Infrastructure

	run_test (a_test: PROCEDURE; a_name: STRING)
			-- Run a single test.
		local
			l_failed: BOOLEAN
		do
			if not l_failed then
				a_test.call (Void)
				passed := passed + 1
				print ("[PASS] " + a_name + "%N")
			end
		rescue
			l_failed := True
			failed := failed + 1
			print ("[FAIL] " + a_name + "%N")
			if attached (create {EXCEPTION_MANAGER}).last_exception as al_e and then attached al_e.description as al_why then
				print ("       why: " + al_why.to_string_8 + "%N")
			end
			retry
		end

	passed: INTEGER
	failed: INTEGER

feature {NONE} -- Test Objects

	lib_tests: LIB_TESTS

end
