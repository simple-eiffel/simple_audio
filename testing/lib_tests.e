note
	description: "Tests for simple_audio library"
	author: "Larry Rix"

class
	LIB_TESTS

inherit
	TEST_SET_BASE

feature -- Tests

	test_initialization
			-- Test audio system initialization.
		local
			audio: SIMPLE_AUDIO
		do
			create audio.make
			assert ("initialized", audio.is_initialized)
			audio.dispose
		end

	test_output_device_enumeration
			-- Test listing output devices.
		local
			audio: SIMPLE_AUDIO
			devices: ARRAYED_LIST [AUDIO_DEVICE]
		do
			create audio.make
			devices := audio.output_devices
			assert ("devices_not_void", devices /= Void)
			-- Most systems have at least one output device
			print ("  Output devices found: " + devices.count.out + "%N")
			across devices as d loop
				print ({STRING_32} "    - " + d.display_name + "%N")
				assert ("device_valid", d.is_valid)
				assert ("device_is_output", d.is_output)
			end
			audio.dispose
		end

	test_input_device_enumeration
			-- Test listing input devices.
		local
			audio: SIMPLE_AUDIO
			devices: ARRAYED_LIST [AUDIO_DEVICE]
		do
			create audio.make
			devices := audio.input_devices
			assert ("devices_not_void", devices /= Void)
			print ("  Input devices found: " + devices.count.out + "%N")
			across devices as d loop
				print ({STRING_32} "    - " + d.display_name + "%N")
				assert ("device_valid", d.is_valid)
				assert ("device_is_input", d.is_input)
			end
			audio.dispose
		end

	test_default_output_device
			-- Test getting default output device.
		local
			audio: SIMPLE_AUDIO
		do
			create audio.make
			if attached audio.default_output as dev then
				print ({STRING_32} "  Default output: " + dev.name + "%N")
				assert ("is_output", dev.is_output)
				assert ("has_name", not dev.name.is_empty)
			else
				print ("  No default output device%N")
			end
			audio.dispose
		end

	test_default_input_device
			-- Test getting default input device.
		local
			audio: SIMPLE_AUDIO
		do
			create audio.make
			if attached audio.default_input as dev then
				print ({STRING_32} "  Default input: " + dev.name + "%N")
				assert ("is_input", dev.is_input)
				assert ("has_name", not dev.name.is_empty)
			else
				print ("  No default input device%N")
			end
			audio.dispose
		end

	test_device_properties
			-- Test device name and ID retrieval.
		local
			audio: SIMPLE_AUDIO
		do
			create audio.make
			if attached audio.default_output as dev then
				assert ("name_not_empty", not dev.name.is_empty)
				assert ("id_not_empty", not dev.id.is_empty)
				assert ("display_name_not_empty", not dev.display_name.is_empty)
				print ({STRING_32} "  Name: " + dev.name + "%N")
				print ({STRING_32} "  ID: " + dev.id + "%N")
			end
			audio.dispose
		end

	test_device_count
			-- Test device counting.
		local
			audio: SIMPLE_AUDIO
		do
			create audio.make
			assert ("counts_match", audio.output_device_count = audio.output_devices.count)
			assert ("input_counts_match", audio.input_device_count = audio.input_devices.count)
			print ("  Output: " + audio.output_device_count.out + ", Input: " + audio.input_device_count.out + "%N")
			audio.dispose
		end

	test_refresh
			-- Test device re-enumeration.
		local
			audio: SIMPLE_AUDIO
			count1, count2: INTEGER
		do
			create audio.make
			count1 := audio.output_device_count
			audio.refresh
			count2 := audio.output_device_count
			assert ("count_consistent", count1 = count2)
			audio.dispose
		end

	test_buffer_creation
			-- Test audio buffer creation.
		local
			buffer: AUDIO_BUFFER
		do
			create buffer.make (1024, 2, 16)
			assert ("frame_count", buffer.frame_count = 1024)
			assert ("channels", buffer.channels = 2)
			assert ("bits", buffer.bits_per_sample = 16)
			assert ("bytes_per_frame", buffer.bytes_per_frame = 4)
			assert ("byte_count", buffer.byte_count = 4096)
		end

	test_buffer_8bit
			-- Test 8-bit buffer.
		local
			buffer: AUDIO_BUFFER
		do
			create buffer.make (100, 1, 8)
			assert ("bytes_per_sample", buffer.bytes_per_sample = 1)
			assert ("byte_count", buffer.byte_count = 100)
		end

	test_buffer_24bit
			-- Test 24-bit buffer.
		local
			buffer: AUDIO_BUFFER
		do
			create buffer.make (100, 2, 24)
			assert ("bytes_per_sample", buffer.bytes_per_sample = 3)
			assert ("bytes_per_frame", buffer.bytes_per_frame = 6)
		end

	test_buffer_32bit
			-- Test 32-bit buffer.
		local
			buffer: AUDIO_BUFFER
		do
			create buffer.make (100, 2, 32)
			assert ("bytes_per_sample", buffer.bytes_per_sample = 4)
			assert ("bytes_per_frame", buffer.bytes_per_frame = 8)
		end

	test_buffer_sample_access
			-- Test reading/writing samples.
		local
			buffer: AUDIO_BUFFER
			value: REAL_64
		do
			create buffer.make (10, 2, 16)

			-- Set and get
			buffer.set_sample (0, 0, 0.5)
			value := buffer.sample_at (0, 0)
			assert ("value_close", (value - 0.5).abs < 0.01)

			buffer.set_sample (5, 1, -0.75)
			value := buffer.sample_at (5, 1)
			assert ("negative_close", (value - (-0.75)).abs < 0.01)
		end

	test_buffer_clear
			-- Test buffer clearing.
		local
			buffer: AUDIO_BUFFER
		do
			create buffer.make (100, 2, 16)
			buffer.set_sample (50, 0, 0.9)
			buffer.clear
			assert ("cleared", buffer.sample_at (50, 0).abs < 0.01)
		end

	test_buffer_sine_wave
			-- Test sine wave generation.
		local
			buffer: AUDIO_BUFFER
			i: INTEGER
			has_positive, has_negative: BOOLEAN
		do
			create buffer.make (1000, 1, 16)
			buffer.fill_sine_wave (440.0, 44100)

			-- Check that we have both positive and negative values (it's a wave)
			from i := 0 until i >= 1000 loop
				if buffer.sample_at (i, 0) > 0.1 then
					has_positive := True
				elseif buffer.sample_at (i, 0) < -0.1 then
					has_negative := True
				end
				i := i + 1
			end

			assert ("has_positive_samples", has_positive)
			assert ("has_negative_samples", has_negative)
		end

	test_empty_device
			-- Test empty device creation.
		local
			dev: AUDIO_DEVICE
		do
			create dev.make_empty
			assert ("not_valid", not dev.is_valid)
			assert ("is_output", dev.is_output)
		end

	test_empty_buffer
			-- Test empty buffer creation.
		local
			buffer: AUDIO_BUFFER
		do
			create buffer.make_empty
			assert ("zero_frames", buffer.frame_count = 0)
			assert ("has_data", buffer.data /= Void)
		end


feature -- MP3 decoding and streaming (0.2.0, GW-25)

	test_mp3_decodes_to_the_tone_it_holds
			-- The fixture is two seconds of 440 Hz, mono, 44.1 kHz. Its Info/LAME
			-- tag says 78 MPEG frames of 1152 samples, less 576 of encoder delay
			-- and 1080 of padding: exactly 88,200 frames, on every platform
			-- (dr_mp3 decodes MP3 everywhere; Media Foundation kept the delay and
			-- padding and gave 90,480). The tone crosses zero about 1,760 times,
			-- and a seek to 1 second leaves exactly 44,100 frames.
		local
			d: AUDIO_DECODER
			l_frames, l_crossings, i: INTEGER
			l_last: REAL_64
			l_done: BOOLEAN
		do
			create d.make
			assert ("opens " + d.last_error.to_string_8, d.open (fixture_path))
			assert ("44.1 kHz", d.sample_rate = 44100)
			assert ("mono", d.channels = 1)
			assert ("two seconds exactly: " + d.duration_seconds.out, d.duration_seconds = 2.0)
			from until l_done loop
				if attached d.read_chunk (4096) as al_chunk then
					from i := 0 until i >= al_chunk.frame_count loop
							-- only clearly signed samples count: the encoder's quiet
							-- padding flickers about zero without being the tone
						if al_chunk.sample_at (i, 0).abs > 0.1 then
							if l_last /= 0.0 and then (al_chunk.sample_at (i, 0) > 0.0) /= (l_last > 0.0) then
								l_crossings := l_crossings + 1
							end
							l_last := al_chunk.sample_at (i, 0)
						end
						i := i + 1
					end
					l_frames := l_frames + al_chunk.frame_count
				else
					l_done := True
				end
			end
			assert ("at the end", d.is_at_end)
			assert ("exactly 88,200 frames: " + l_frames.out, l_frames = 88200)
			assert ("440 Hz: " + l_crossings.out + " zero crossings", (l_crossings - 1760).abs < 90)
			assert ("seeks", d.seek (1.0))
			assert ("from one second: " + d.position_seconds.out, d.position_seconds = 1.0)
			l_frames := 0
			from l_done := False until l_done loop
				if attached d.read_chunk (4096) as al_chunk then
					l_frames := l_frames + al_chunk.frame_count
				else
					l_done := True
				end
			end
			assert ("exactly half left: " + l_frames.out, l_frames = 44100)
			d.close
			assert ("closed", not d.is_open)
		end

	test_mp3_float_decode_is_exact
			-- The float decoder reads the fixture to the same exact shape as the
			-- 16-bit one: 88,200 frames, 44,100 Hz, mono, 2.0 seconds, the end
			-- reported as an end and not an error. The samples go to
			-- testing/output/mp3_float_<platform>.f32 for tools/compare_f32.py.
		local
			d: AUDIO_FLOAT_DECODER
			l_all: ARRAYED_LIST [REAL_32]
			l_file: RAW_FILE
			l_done: BOOLEAN
			i: INTEGER
		do
			l_all := decode_fixture_floats
			assert ("exactly 88,200 frames: " + l_all.count.out, l_all.count = 88200)
			create d.make
			assert ("opens " + d.last_error.to_string_8, d.open (fixture_path))
			assert ("44,100 Hz", d.sample_rate = 44100)
			assert ("mono", d.channels = 1)
			assert ("two seconds exactly: " + d.duration_seconds.out, d.duration_seconds = 2.0)
			from until l_done loop
				l_done := d.read_float_chunk (4096) = Void
			end
			assert ("ended, not failed", d.is_end_of_stream and not d.has_error)
			d.close
			create l_file.make_with_name (output_directory + "/mp3_float_" + platform_name + ".f32")
			l_file.open_write
			from i := 1 until i > l_all.count loop
				l_file.put_real (l_all.i_th (i))
				i := i + 1
			end
			l_file.close
		end

	test_mp3_seek_equals_one_shot_decode
			-- A seek to frame N then a read gives exactly the samples a one-shot
			-- decode holds from frame N, for both decoders, at the frame
			-- boundaries of the MPEG frames (1151, 1152) and the ends.
		local
			l_all: ARRAYED_LIST [REAL_32]
			l_whole: ARRAYED_LIST [REAL_64]
			d: AUDIO_FLOAT_DECODER
			e: AUDIO_DECODER
			l_starts: ARRAY [INTEGER]
			l_start, k: INTEGER
			l_ok: BOOLEAN
		do
			l_all := decode_fixture_floats
			l_whole := decode_fixture_samples
			assert ("one-shot frames", l_all.count = 88200 and l_whole.count = 88200)
			l_starts := <<0, 1, 1151, 1152, 44100, 88199>>
			create d.make
			assert ("float opens", d.open (fixture_path))
			create e.make
			assert ("16-bit opens", e.open (fixture_path))
			across l_starts as ic loop
				l_start := ic
				assert ("float seeks to " + l_start.out, d.seek (l_start / 44100.0))
				assert ("float lands on frame " + l_start.out + ": " + d.position_seconds.out, (d.position_seconds * 44100.0).rounded = l_start)
				if attached d.read_float_chunk (4096) as al_chunk then
					assert ("float chunk covers the tail from " + l_start.out, al_chunk.frame_count = (88200 - l_start).min (4096))
					l_ok := True
					from k := 0 until k >= al_chunk.frame_count loop
						if al_chunk.item (k, 0) /= l_all.i_th (l_start + k + 1) then
							l_ok := False
						end
						k := k + 1
					end
					assert ("float samples from " + l_start.out + " equal the one-shot decode", l_ok)
				else
					assert ("float chunk after seek to " + l_start.out, False)
				end
				assert ("16-bit seeks to " + l_start.out, e.seek (l_start / 44100.0))
				if attached e.read_chunk (4096) as al_chunk then
					assert ("16-bit chunk covers the tail from " + l_start.out, al_chunk.frame_count = (88200 - l_start).min (4096))
					l_ok := True
					from k := 0 until k >= al_chunk.frame_count loop
						if al_chunk.sample_at (k, 0) /= l_whole.i_th (l_start + k + 1) then
							l_ok := False
						end
						k := k + 1
					end
					assert ("16-bit samples from " + l_start.out + " equal the one-shot decode", l_ok)
				else
					assert ("16-bit chunk after seek to " + l_start.out, False)
				end
			end
			d.close
			e.close
		end

	test_mp3_opens_a_non_ascii_path
			-- A copy of the fixture in a folder and file named with e-acute and a
			-- Hebrew letter opens and decodes to the same 88,200 frames.
		local
			l_dir_name, l_file_name: STRING_32
			l_dir: DIRECTORY
			l_path: PATH
			l_in, l_out: RAW_FILE
			l_bytes: MANAGED_POINTER
			d: AUDIO_DECODER
			l_frames: INTEGER
			l_done: BOOLEAN
		do
			create l_dir_name.make_empty
			l_dir_name.append_string_general ("mp3_")
			l_dir_name.append_character ((233).to_character_32)
			l_dir_name.append_character ((1488).to_character_32)
			create l_file_name.make_empty
			l_file_name.append_string_general ("tone_")
			l_file_name.append_character ((233).to_character_32)
			l_file_name.append_character ((1488).to_character_32)
			l_file_name.append_string_general (".mp3")
			create l_path.make_from_string (scratch_directory)
			l_path := l_path.extended (l_dir_name)
			create l_dir.make_with_path (l_path)
			if not l_dir.exists then
				l_dir.recursive_create_dir
			end
			l_path := l_path.extended (l_file_name)
			create l_in.make_with_name (fixture_path)
			l_in.open_read
			create l_bytes.make (l_in.count)
			l_in.read_to_managed_pointer (l_bytes, 0, l_in.count)
			l_in.close
			create l_out.make_with_path (l_path)
			l_out.open_write
			l_out.put_managed_pointer (l_bytes, 0, l_bytes.count)
			l_out.close
			create d.make
			assert ("non-ASCII path opens: " + d.last_error.to_string_8, d.open (l_path.name))
			assert ("44,100 Hz mono", d.sample_rate = 44100 and d.channels = 1)
			assert ("two seconds exactly", d.duration_seconds = 2.0)
			from until l_done loop
				if attached d.read_chunk (4096) as al_chunk then
					l_frames := l_frames + al_chunk.frame_count
				else
					l_done := True
				end
			end
			assert ("exactly 88,200 frames: " + l_frames.out, l_frames = 88200)
			d.close
			create l_out.make_with_path (l_path)
			l_out.delete
			l_dir.delete
		end

	test_mp3_named_files_that_are_not_mp3
			-- A text file named .mp3 fails to open with a message and no crash;
			-- a WAV file named .mp3 still opens, through the platform decoder.
		local
			l_buffer: AUDIO_FLOAT_BUFFER
			d: AUDIO_DECODER
			f: AUDIO_FLOAT_DECODER
			l_text, l_wav: STRING_32
			l_frames, l_frame: INTEGER
			l_done: BOOLEAN
		do
			l_text := scratch_path ("not_audio.mp3")
			write_text_file (l_text, "This is not an MP3, it is a line of text pretending to be one. It has no frame sync at all.")
			create d.make
			assert ("text file does not open", not d.open (l_text))
			assert ("has_error", d.has_error)
			assert ("a message: " + d.last_error.to_string_8, not d.last_error.is_empty)
			assert ("not open", not d.is_open)
			create f.make
			assert ("text file does not open as float", not f.open (l_text))
			assert ("float has_error and a message", f.has_error and not f.last_error.is_empty)
			l_wav := scratch_path ("wav_named_mp3.mp3")
			create l_buffer.make (4410, 2, 44100)
			from l_frame := 0 until l_frame >= 4410 loop
				l_buffer.put (expected_sample (l_frame, 0), l_frame, 0)
				l_buffer.put (expected_sample (l_frame, 1), l_frame, 1)
				l_frame := l_frame + 1
			end
			l_buffer.save_to_wav (l_wav)
			assert ("wav saved " + l_buffer.last_error, l_buffer.is_saved)
			create d.make
			assert ("WAV named .mp3 opens: " + d.last_error.to_string_8, d.open (l_wav))
			assert ("own rate and channels", d.sample_rate = 44100 and d.channels = 2)
			from until l_done loop
				if attached d.read_chunk (1000) as al_chunk then
					l_frames := l_frames + al_chunk.frame_count
				else
					l_done := True
				end
			end
			assert ("every frame of the WAV: " + l_frames.out, l_frames = 4410)
			assert ("ended, not failed", d.is_end_of_stream and not d.has_error)
			d.close
		end

	test_a_file_streams_into_a_sink
			-- The player keeps a 0.1-second sink topped up while it drains in
			-- 50-millisecond steps: everything is heard, the clock follows,
			-- the end is told once, and a seek replays from there.
		local
			d: AUDIO_DECODER
			l_sink: AUDIO_TEST_SINK
			l_player: AUDIO_FILE_PLAYER
			i: INTEGER
		do
			create d.make
			assert ("opens", d.open (fixture_path))
			create l_sink.make (44100, 1, 4410)
			create l_player.make (d, l_sink)
			l_player.set_on_finished (agent do finished_count := finished_count + 1 end)
			finished_count := 0
			l_player.play
			assert ("playing", l_player.is_playing)
			from i := 1 until i > 20 loop
				l_sink.drain (2205)
				l_player.pump
				i := i + 1
			end
			assert ("the clock follows what is heard: " + l_player.position_seconds.out, (l_player.position_seconds - 1.0).abs < 0.1)
			l_player.pause
			l_sink.drain (2205)
			assert ("paused: nothing more is heard", l_sink.queued > 0 and l_player.is_paused)
			l_player.play
			from i := 1 until l_player.is_finished or i > 200 loop
				l_sink.drain (2205)
				l_player.pump
				i := i + 1
			end
			assert ("finished", l_player.is_finished)
			assert ("told once", finished_count = 1)
			assert ("everything was given: " + l_sink.heard.count.out, (l_sink.heard.count - 88200).abs < 3000)
			assert ("the clock at the end: " + l_player.position_seconds.out, (l_player.position_seconds - 2.0).abs < 0.1)
			l_sink.heard.wipe_out
			l_player.seek (1.5)
			l_player.play
			from i := 1 until l_player.is_finished or i > 200 loop
				l_sink.drain (2205)
				l_player.pump
				i := i + 1
			end
			assert ("a seek replays the last half second: " + l_sink.heard.count.out, (l_sink.heard.count - 22050).abs < 3000)
			assert ("told again after the seek", finished_count = 2)
			d.close
		end

feature -- Scan 21

	test_scan21_play_starts_the_device_with_sound_queued
			-- A device takes nothing while stopped: `play' must start it, then
			-- fill it - not fill a stopped device that drops the audio.
		local
			d: AUDIO_DECODER
			l_sink: AUDIO_TEST_SINK
			l_player: AUDIO_FILE_PLAYER
		do
			create d.make
			assert ("opens", d.open (fixture_path))
			create l_sink.make (44100, 1, 4410)
			create l_player.make (d, l_sink)
			l_player.play
			assert ("started with sound queued: " + l_sink.queued.out, l_sink.is_started and l_sink.queued > 0)
			d.close
		end

	test_scan21_seek_forgets_what_the_device_held
			-- A seek drops the old audio the device still holds, so the clock
			-- reads the new place at once (and never goes below zero).
		local
			d: AUDIO_DECODER
			l_sink: AUDIO_TEST_SINK
			l_player: AUDIO_FILE_PLAYER
		do
			create d.make
			assert ("opens", d.open (fixture_path))
			create l_sink.make (44100, 1, 4410)
			create l_player.make (d, l_sink)
			l_player.play
			l_sink.drain (2205)
			l_player.pump
			l_player.seek (0.0)
			assert ("the old audio is forgotten", l_sink.queued = 0)
			assert ("the clock reads the new place: " + l_player.position_seconds.out, l_player.position_seconds.abs < 0.001)
			l_player.pump
			assert ("and fills again from there", l_sink.queued > 0)
			d.close
		end

	test_scan21_a_device_that_will_not_start_says_so
		local
			d: AUDIO_DECODER
			l_sink: AUDIO_TEST_SINK
			l_player: AUDIO_FILE_PLAYER
		do
			create d.make
			assert ("opens", d.open (fixture_path))
			create l_sink.make (44100, 1, 4410)
			l_sink.set_refuses_start (True)
			create l_player.make (d, l_sink)
			l_player.play
			assert ("not playing", not l_player.is_playing)
			assert ("and it says why", not l_player.last_error.is_empty)
			d.close
		end

feature -- Practice audio (1.2.0)

	test_float_decode_round_trip
			-- A float WAV the library wrote decodes to the same REAL_32 samples
			-- at its own rate and channel count, chunk by chunk, and a seek
			-- lands where it says; the MP3 fixture decodes to float too.
		local
			l_buffer: AUDIO_FLOAT_BUFFER
			d: AUDIO_FLOAT_DECODER
			l_path: STRING_32
			l_frame, l_channel, l_total, l_chunks, l_worst_index: INTEGER
			l_worst, l_diff: REAL_32
			l_done: BOOLEAN
		do
			l_path := scratch_path ("float_round_trip.wav")
			create l_buffer.make (4410, 2, 44100)
			from l_frame := 0 until l_frame >= 4410 loop
				l_buffer.put (expected_sample (l_frame, 0), l_frame, 0)
				l_buffer.put (expected_sample (l_frame, 1), l_frame, 1)
				l_frame := l_frame + 1
			end
			l_buffer.save_to_wav (l_path)
			assert ("saved " + l_buffer.last_error, l_buffer.is_saved)
			create d.make
			assert ("opens " + d.last_error.to_string_8, d.open (l_path))
			assert ("own rate", d.sample_rate = 44100)
			assert ("own channels", d.channels = 2)
			assert ("32 bits", d.bits_per_sample = 32)
			from until l_done loop
				if attached d.read_float_chunk (1000) as al_chunk then
					assert ("chunk format", al_chunk.channels = 2 and al_chunk.sample_rate = 44100)
					from l_frame := 0 until l_frame >= al_chunk.frame_count loop
						from l_channel := 0 until l_channel > 1 loop
							l_diff := (al_chunk.item (l_frame, l_channel) - expected_sample (l_total + l_frame, l_channel)).abs
							if l_diff > l_worst then
								l_worst := l_diff
								l_worst_index := l_total + l_frame
							end
							l_channel := l_channel + 1
						end
						l_frame := l_frame + 1
					end
					l_total := l_total + al_chunk.frame_count
					l_chunks := l_chunks + 1
				else
					l_done := True
				end
			end
			assert ("every frame: " + l_total.out, l_total = 4410)
			assert ("in several chunks: " + l_chunks.out, l_chunks >= 5)
			assert ("the samples are the written ones, worst error " + l_worst.out + " at " + l_worst_index.out, l_worst < 0.000001)
			assert ("ended, not failed", d.is_end_of_stream and not d.has_error)
			assert ("seeks", d.seek (0.05))
			assert ("seek clears the end", not d.is_end_of_stream)
			if attached d.read_float_chunk (10) as al_chunk then
				l_frame := (0.05 * 44100.0).rounded
				assert ("from 0.05 s: " + al_chunk.item (0, 0).out, (al_chunk.item (0, 0) - expected_sample (l_frame, 0)).abs < 0.00001)
			else
				assert ("a chunk after the seek", False)
			end
			d.close
			assert ("closed", not d.is_open)
				-- the MP3 fixture, float: the same file the 16-bit decoder reads
			create d.make
			assert ("fixture opens " + d.last_error.to_string_8, d.open (fixture_path))
			assert ("fixture mono 44.1 kHz", d.channels = 1 and d.sample_rate = 44100)
			l_total := 0
			l_worst := 0.0
			l_done := False
			from until l_done loop
				if attached d.read_float_chunk (4096) as al_chunk then
					l_total := l_total + al_chunk.frame_count
					if al_chunk.peak > l_worst then
						l_worst := al_chunk.peak
					end
				else
					l_done := True
				end
			end
			assert ("fixture frames: " + l_total.out, l_total = 88200)
			assert ("fixture tone is audible and in range: " + l_worst.out, l_worst > 0.1 and l_worst < 1.5)
			d.close
		end

	test_float_wav_keeps_samples_over_one
			-- A sample of 1.5 is written and read back as 1.5 (the 16-bit
			-- buffer clips it); the file is IEEE float (format tag 3), and
			-- more than two channels use WAVE_FORMAT_EXTENSIBLE.
		local
			l_buffer: AUDIO_FLOAT_BUFFER
			l_clipped: AUDIO_BUFFER
			d: AUDIO_FLOAT_DECODER
			l_file: RAW_FILE
			l_head: MANAGED_POINTER
			l_path: STRING_32
		do
			l_path := scratch_path ("float_over_one.wav")
			create l_buffer.make (4, 1, 48000)
			l_buffer.put (1.5, 0, 0)
			l_buffer.put (-2.25, 1, 0)
			l_buffer.put (0.5, 2, 0)
			l_buffer.put (1.0, 3, 0)
			assert ("peak is 2.25: " + l_buffer.peak.out, l_buffer.peak = 2.25)
			l_buffer.save_to_wav (l_path)
			assert ("saved " + l_buffer.last_error, l_buffer.is_saved)
				-- the bytes: RIFF, format tag 3, mono, 48 kHz, 32 bits, then the floats
			create l_file.make_open_read (l_path)
			create l_head.make (74)
			l_file.read_to_managed_pointer (l_head, 0, 74)
			l_file.close
			assert ("RIFF", l_head.read_natural_8 (0) = 82 and l_head.read_natural_8 (3) = 70)
			assert ("format tag 3 (IEEE float)", l_head.read_integer_16 (20) = 3)
			assert ("mono", l_head.read_integer_16 (22) = 1)
			assert ("48 kHz", l_head.read_integer_32 (24) = 48000)
			assert ("32 bits", l_head.read_integer_16 (34) = 32)
			assert ("data chunk after the fact chunk", l_head.read_natural_8 (50) = 100 and l_head.read_integer_32 (54) = 16)
			assert ("the file holds 1.5", l_head.read_real_32 (58) = 1.5)
			assert ("and -2.25", l_head.read_real_32 (62) = -2.25)
			create d.make
			assert ("opens " + d.last_error.to_string_8, d.open (l_path))
			if attached d.read_float_chunk (100) as al_chunk then
				assert ("four frames", al_chunk.frame_count = 4)
				assert ("decoder returns 1.5: " + al_chunk.item (0, 0).out, al_chunk.item (0, 0) = 1.5)
				assert ("decoder returns -2.25: " + al_chunk.item (1, 0).out, al_chunk.item (1, 0) = -2.25)
				assert ("decoder returns 0.5", al_chunk.item (2, 0) = 0.5)
			else
				assert ("a chunk " + d.last_error.to_string_8, False)
			end
			d.close
				-- the 16-bit path is unchanged: it still writes tag 1 with a 44-byte header
			create l_clipped.make (1, 1, 16)
			l_clipped.set_sample (0, 0, 1.0)
			l_clipped.save_to_wav (scratch_path ("sixteen_bit.wav")).do_nothing
			create l_file.make_open_read (scratch_path ("sixteen_bit.wav"))
			create l_head.make (44)
			l_file.read_to_managed_pointer (l_head, 0, 44)
			l_file.close
			assert ("16-bit file: tag 1, 16 bits, 2 data bytes", l_head.read_integer_16 (20) = 1 and l_head.read_integer_16 (34) = 16 and l_head.read_integer_32 (40) = 2)
				-- six channels: WAVE_FORMAT_EXTENSIBLE with the float sub-format
			create l_buffer.make (3, 6, 48000)
			l_buffer.put (1.75, 1, 5)
			l_buffer.save_to_wav (scratch_path ("float_six.wav"))
			assert ("six channels saved", l_buffer.is_saved)
			create l_file.make_open_read (scratch_path ("float_six.wav"))
			create l_head.make (80)
			l_file.read_to_managed_pointer (l_head, 0, 80)
			l_file.close
			assert ("extensible tag", l_head.read_integer_16 (20) = (0xFFFE).as_integer_16)
			assert ("six channels", l_head.read_integer_16 (22) = 6)
			assert ("22 extra bytes", l_head.read_integer_16 (36) = 22)
			assert ("float sub-format", l_head.read_integer_32 (44) = 3 and l_head.read_natural_8 (59) = 0x71)
			create d.make
			assert ("six channels decode " + d.last_error.to_string_8, d.open (scratch_path ("float_six.wav")))
			assert ("decoded as six", d.channels = 6)
			if attached d.read_float_chunk (10) as al_chunk then
				assert ("1.75 survives six channels: " + al_chunk.item (1, 5).out, al_chunk.item (1, 5) = 1.75)
			else
				assert ("a six-channel chunk " + d.last_error.to_string_8, False)
			end
			d.close
		end

	test_end_of_stream_is_not_an_error
			-- Void from `read_chunk' is told apart: a whole file ends cleanly,
			-- a file that cannot be decoded has an error, and a WAV cut short
			-- of its header's promise is an error, not an end.
		local
			d: AUDIO_DECODER
			f: AUDIO_FLOAT_DECODER
			l_buffer: AUDIO_FLOAT_BUFFER
			l_path, l_cut: STRING_32
			l_done: BOOLEAN
			l_frames: INTEGER
		do
				-- a whole file: ends, no error
			create d.make
			assert ("opens", d.open (fixture_path))
			assert ("no error before reading", not d.has_error and not d.is_end_of_stream)
			from until l_done loop
				if attached d.read_chunk (4096) then
					assert ("data is neither end nor error", not d.has_error and not d.is_end_of_stream)
				else
					l_done := True
				end
			end
			assert ("ended", d.is_end_of_stream and d.is_at_end)
			assert ("not failed", not d.has_error and d.last_error.is_empty)
			d.close
				-- a file that is not audio: open fails with an error
			l_path := scratch_path ("not_audio.wav")
			write_text_file (l_path, "this is not a sound file at all, only words")
			create d.make
			assert ("garbage does not open", not d.open (l_path))
			assert ("it is an error", d.has_error and not d.is_end_of_stream)
			assert ("and says why", not d.last_error.is_empty)
			create f.make
			assert ("garbage does not open as float", not f.open (l_path))
			assert ("float decoder: an error", f.has_error and not f.is_end_of_stream)
				-- a WAV cut short: header promises 1 second, the file holds a quarter
			create l_buffer.make (48000, 1, 48000)
			l_buffer.put (0.25, 100, 0)
			l_path := scratch_path ("whole.wav")
			l_cut := scratch_path ("cut_short.wav")
			l_buffer.save_to_wav (l_path)
			copy_file_head (l_path, l_cut, 58 + 48000)
			create f.make
			assert ("cut file opens " + f.last_error.to_string_8, f.open (l_cut))
			l_done := False
			l_frames := 0
			from until l_done loop
				if attached f.read_float_chunk (4096) as al_chunk then
					l_frames := l_frames + al_chunk.frame_count
				else
					l_done := True
				end
			end
			assert ("the cut file gave up part of it: " + l_frames.out, l_frames > 0 and l_frames < 48000)
			assert ("a cut file is an error, not an end", f.has_error and not f.is_end_of_stream)
			assert ("with a reason", not f.last_error.is_empty)
			assert ("a seek back clears it", f.seek (0.0) and not f.has_error)
			f.close
		end

	test_wav_buffer_with_bad_chunk_sizes_is_invalid_not_a_crash
			-- A WAV still being written (its data size 0, the samples after it read as a chunk of size
			-- -128) and one whose fmt chunk claims more than the file holds are not valid, with a reason,
			-- and do not crash. A data chunk longer than the file (cut short, or a streamed size of
			-- 0xFFFFFFFF) keeps the frames that are there.
		local
			l_payload: MANAGED_POINTER
			l_buffer: AUDIO_BUFFER
		do
			create l_payload.make (64)
			put_tag (l_payload, 0, "abcd")
			l_payload.put_integer_32_le (-128, 4)
			write_wav_file (scratch_path ("still_writing.wav"), 16, 0, l_payload)
			create l_buffer.make_from_wav (scratch_path ("still_writing.wav"))
			assert ("still being written: not valid", not l_buffer.is_valid)
			assert ("with a reason", not l_buffer.last_error.is_empty)
			write_wav_file (scratch_path ("huge_fmt.wav"), 0x7FFFFFF0, 64, l_payload)
			create l_buffer.make_from_wav (scratch_path ("huge_fmt.wav"))
			assert ("fmt past the end: not valid, with a reason", not l_buffer.is_valid and not l_buffer.last_error.is_empty)
			write_wav_file (scratch_path ("cut_data.wav"), 16, 4000, l_payload)
			create l_buffer.make_from_wav (scratch_path ("cut_data.wav"))
			assert ("cut short: the 16 frames there " + l_buffer.frame_count.out, l_buffer.is_valid and l_buffer.frame_count = 16)
			write_wav_file (scratch_path ("streamed.wav"), 16, -1, l_payload)
			create l_buffer.make_from_wav (scratch_path ("streamed.wav"))
			assert ("streamed size: the 16 frames there " + l_buffer.frame_count.out, l_buffer.is_valid and l_buffer.frame_count = 16)
		end

	test_play_position_advances_while_playing
			-- A quiet tone of 0.5 seconds: the backend's own position starts
			-- near zero, advances about as fast as the clock while playing,
			-- never passes what was submitted, and stands still when stopped.
			-- Needs an output device: prints SKIPPED and passes without one.
		local
			l_stream: detachable AUDIO_STREAM
			l_first, l_second, l_third: INTEGER_64
			l_buffer: AUDIO_BUFFER
			l_written: INTEGER
			l_env: EXECUTION_ENVIRONMENT
		do
			create l_env
			l_stream := quiet_output_stream (44100, 2)
			if device_present then
				assert ("the stream opens at 44.1 kHz", l_stream /= Void)
			end
			if attached l_stream as al_stream then
				assert ("the backend has a position clock", al_stream.has_play_position)
				l_buffer := quiet_tone (44100, 0.5)
				al_stream.start
				assert ("starts", al_stream.is_started)
				assert ("near zero before playing: " + al_stream.played_frames.out, al_stream.played_frames < 4410)
				l_written := al_stream.write_frames (l_buffer, 0, l_buffer.frame_count)
				assert ("all queued: " + l_written.out, l_written = l_buffer.frame_count)
				l_env.sleep (150_000_000)
				l_first := al_stream.played_frames
				l_env.sleep (200_000_000)
				l_second := al_stream.played_frames
				assert ("it advances: " + l_first.out + " then " + l_second.out, l_second > l_first)
				assert ("about 8820 frames in 200 ms: " + (l_second - l_first).out, (l_second - l_first) > 4410 and (l_second - l_first) < 14000)
				assert ("never past what was submitted: " + l_second.out, l_second <= l_written.to_integer_64 + 4410)
				al_stream.stop
				l_third := al_stream.played_frames
				l_env.sleep (100_000_000)
				assert ("still while stopped: " + l_third.out + " then " + al_stream.played_frames.out, (al_stream.played_frames - l_third).abs < 2205)
				al_stream.close
			end
			release_audio
		end

	test_stream_opens_at_the_callers_rate
			-- 44.1 kHz stereo and 22.05 kHz mono streams are accepted whatever
			-- the device mixes at (before 1.2.0 a rate other than the mix rate
			-- gave Void). Needs an output device: prints SKIPPED and passes
			-- without one.
		local
			l_stream: detachable AUDIO_STREAM
		do
			l_stream := quiet_output_stream (44100, 2)
			if device_present then
				assert ("44.1 kHz accepted", l_stream /= Void)
			end
			if attached l_stream as al_stream then
				assert ("keeps the callers rate: " + al_stream.sample_rate.out, al_stream.sample_rate = 44100 and al_stream.channels = 2)
				al_stream.close
				if attached audio_holder as al_audio and then attached al_audio.default_output as al_device then
					if attached al_audio.create_output_stream (al_device, 22050, 1, 16) as al_mono then
						assert ("22.05 kHz mono", al_mono.sample_rate = 22050 and al_mono.channels = 1)
						al_mono.close
					else
						assert ("22.05 kHz mono accepted", False)
					end
				end
			end
			release_audio
		end

feature -- MP4 sound (1.3.0)

	test_mp4_sound_decodes_to_its_tone
			-- testing/fixtures/tone_440_2s.mp4 holds two seconds of 440 Hz, mono,
			-- 44.1 kHz, as AAC beside a small video track. Every platform opens
			-- its sound: Media Foundation on Windows, AVFoundation on macOS,
			-- FFmpeg on Linux. The file's edit list cuts AAC's encoder delay and
			-- padding, so exactly 88,200 frames come out on every platform (Media
			-- Foundation ignores the list and gave 90,112, the tone 1,024 frames
			-- late). The tone crosses zero about 1,760 times; at half a second it
			-- is in phase with a sine that starts at frame 0 (1,024 frames late is
			-- 1.37 radians off); a seek to 1 second lands there and leaves half.
		local
			d: AUDIO_FLOAT_DECODER
			l_all: ARRAYED_LIST [REAL_32]
			l_math: DOUBLE_MATH
			l_frames, l_crossings, i: INTEGER
			l_x, l_last, l_w, l_in, l_across: REAL_64
			l_done: BOOLEAN
		do
			create d.make
			assert ("opens " + d.last_error.to_string_8, d.open (mp4_fixture_path))
			assert ("44.1 kHz: " + d.sample_rate.out, d.sample_rate = 44100)
			assert ("mono: " + d.channels.out, d.channels = 1)
			assert ("two seconds: " + d.duration_seconds.out, (d.duration_seconds - 2.0).abs < 0.03)
			from until l_done loop
				if attached d.read_float_chunk (4096) as al_chunk then
					from i := 0 until i >= al_chunk.frame_count loop
						l_x := al_chunk.item (i, 0)
						if l_x.abs > 0.1 then
							if l_last /= 0.0 and then (l_x > 0.0) /= (l_last > 0.0) then
								l_crossings := l_crossings + 1
							end
							l_last := l_x
						end
						i := i + 1
					end
					l_frames := l_frames + al_chunk.frame_count
				else
					l_done := True
				end
			end
			assert ("ended, not failed", d.is_end_of_stream and not d.has_error)
			assert ("exactly 88,200 frames: " + l_frames.out, l_frames = 88200)
			assert ("440 Hz: " + l_crossings.out + " zero crossings", (l_crossings - 1760).abs < 90)
			l_all := decode_floats_of (mp4_fixture_path)
			create l_math
			from i := 22050 until i >= 26460 loop
				l_x := l_all.i_th (i + 1)
				l_w := 2.0 * l_math.pi * 440.0 * i / 44100.0
				l_in := l_in + l_x * l_math.sine (l_w)
				l_across := l_across + l_x * l_math.cosine (l_w)
				i := i + 1
			end
			assert ("in phase with frame 0: " + l_in.out + ", " + l_across.out, l_in > 0.0 and l_across.abs < 0.1 * l_in)
			assert ("seeks", d.seek (1.0))
			assert ("at one second: " + d.position_seconds.out, (d.position_seconds - 1.0).abs < 0.001)
			l_frames := 0
			from l_done := False until l_done loop
				if attached d.read_float_chunk (4096) as al_chunk then
					l_frames := l_frames + al_chunk.frame_count
				else
					l_done := True
				end
			end
			assert ("exactly half left: " + l_frames.out, l_frames = 44100)
			d.close
		end

	test_mp4_seek_equals_one_shot_decode
			-- A seek then a read gives the samples a one-shot decode holds from
			-- that frame, within 0.001: at the start, inside the first AAC
			-- packet, on packet boundaries, in the middle and near the end.
		local
			l_all: ARRAYED_LIST [REAL_32]
			d: AUDIO_FLOAT_DECODER
			l_starts: ARRAY [INTEGER]
			l_start, k, l_bad: INTEGER
			l_a, l_b: REAL_64
		do
			l_all := decode_floats_of (mp4_fixture_path)
			assert ("one-shot decode: " + l_all.count.out, l_all.count > 87000)
			l_starts := <<0, 1, 1023, 1024, 22050, 44100, l_all.count - 100>>
			create d.make
			assert ("opens", d.open (mp4_fixture_path))
			across l_starts as ic loop
				l_start := ic
				assert ("seeks to " + l_start.out, d.seek (l_start / 44100.0))
				assert ("lands on frame " + l_start.out + ": " + d.position_seconds.out, (d.position_seconds * 44100.0).rounded = l_start)
				if attached d.read_float_chunk (4096) as al_chunk then
					assert ("chunk from " + l_start.out + ": " + al_chunk.frame_count.out, al_chunk.frame_count > 0 and al_chunk.frame_count <= l_all.count - l_start)
					l_bad := 0
					from k := 0 until k >= al_chunk.frame_count loop
						l_a := al_chunk.item (k, 0)
						l_b := l_all.i_th (l_start + k + 1)
						if (l_a - l_b).abs > 0.001 then
							l_bad := l_bad + 1
						end
						k := k + 1
					end
					assert ("samples from " + l_start.out + " equal the one-shot decode: " + l_bad.out + " differ", l_bad = 0)
				else
					assert ("chunk after seek to " + l_start.out, False)
				end
			end
			d.close
		end

feature {NONE} -- Practice audio helpers

	expected_sample (a_frame, a_channel: INTEGER): REAL_32
			-- What the round-trip test writes: two different tones, one over 1.0.
		do
			if a_channel = 0 then
				Result := (1.5 * (create {DOUBLE_MATH}).sine (a_frame * 0.05)).truncated_to_real
			else
				Result := (0.25 * (create {DOUBLE_MATH}).sine (a_frame * 0.11)).truncated_to_real
			end
		end

	scratch_directory: STRING_32
			-- Where tests put the audio they generate: SIMPLE_AUDIO_TEST_DIR,
			-- else the system's temporary folder; never the repository.
		local
			l_env: EXECUTION_ENVIRONMENT
			l_dir: DIRECTORY
		do
			create l_env
			if attached l_env.item ("SIMPLE_AUDIO_TEST_DIR") as al_dir and then not al_dir.is_empty then
				Result := al_dir.to_string_32
			elseif attached l_env.item ("TEMP") as al_temp and then not al_temp.is_empty then
				Result := al_temp.to_string_32
			elseif attached l_env.item ("TMPDIR") as al_tmp and then not al_tmp.is_empty then
				Result := al_tmp.to_string_32
			else
				Result := {STRING_32} "/tmp"
			end
			create l_dir.make_with_name (Result)
			if not l_dir.exists then
				l_dir.recursive_create_dir
			end
		end

	scratch_path (a_name: READABLE_STRING_GENERAL): STRING_32
			-- `a_name' inside `scratch_directory'.
		do
			Result := (create {PATH}.make_from_string (scratch_directory)).extended (a_name).name.to_string_32
		end

	write_text_file (a_path, a_text: READABLE_STRING_GENERAL)
		local
			l_file: PLAIN_TEXT_FILE
		do
			create l_file.make_with_name (a_path)
			l_file.open_write
			l_file.put_string (a_text.to_string_8)
			l_file.close
		end

	write_wav_file (a_path: READABLE_STRING_GENERAL; a_fmt_size, a_data_size: INTEGER; a_payload: MANAGED_POINTER)
			-- A 16-bit stereo 44,100 Hz WAV at `a_path' whose RIFF size says 8, whose fmt chunk size says
			-- `a_fmt_size' and data chunk size says `a_data_size', followed by `a_payload'.
		local
			l_head: MANAGED_POINTER
			l_file: RAW_FILE
		do
			create l_head.make (44)
			put_tag (l_head, 0, "RIFF")
			l_head.put_integer_32_le (8, 4)
			put_tag (l_head, 8, "WAVE")
			put_tag (l_head, 12, "fmt ")
			l_head.put_integer_32_le (a_fmt_size, 16)
			l_head.put_integer_16_le (1, 20)
			l_head.put_integer_16_le (2, 22)
			l_head.put_integer_32_le (44100, 24)
			l_head.put_integer_32_le (176400, 28)
			l_head.put_integer_16_le (4, 32)
			l_head.put_integer_16_le (16, 34)
			put_tag (l_head, 36, "data")
			l_head.put_integer_32_le (a_data_size, 40)
			create l_file.make_with_name (a_path)
			l_file.open_write
			l_file.put_managed_pointer (l_head, 0, 44)
			l_file.put_managed_pointer (a_payload, 0, a_payload.count)
			l_file.close
		end

	put_tag (a_bytes: MANAGED_POINTER; a_at: INTEGER; a_tag: STRING_8)
			-- `a_tag' as ASCII bytes into `a_bytes' at `a_at'.
		local
			i: INTEGER
		do
			from i := 1 until i > a_tag.count loop
				a_bytes.put_natural_8 (a_tag [i].code.to_natural_8, a_at + i - 1)
				i := i + 1
			end
		end

	copy_file_head (a_from, a_to: READABLE_STRING_GENERAL; a_bytes: INTEGER)
			-- The first `a_bytes' of `a_from' as `a_to'.
		local
			l_in, l_out: RAW_FILE
			l_data: MANAGED_POINTER
		do
			create l_in.make_with_name (a_from)
			l_in.open_read
			create l_data.make (a_bytes)
			l_in.read_to_managed_pointer (l_data, 0, a_bytes)
			l_in.close
			create l_out.make_with_name (a_to)
			l_out.open_write
			l_out.put_managed_pointer (l_data, 0, a_bytes)
			l_out.close
		end

	quiet_tone (a_rate: INTEGER; a_seconds: REAL_64): AUDIO_BUFFER
			-- A 440 Hz stereo tone at 3 percent of full scale: audible, not loud.
		local
			l_frame, l_frames: INTEGER
			l_value: REAL_64
		do
			l_frames := (a_rate * a_seconds).truncated_to_integer
			create Result.make (l_frames, 2, 16)
			Result.set_sample_rate (a_rate)
			from l_frame := 0 until l_frame >= l_frames loop
				l_value := 0.03 * (create {DOUBLE_MATH}).sine (6.283185307179586 * 440.0 * l_frame / a_rate)
				Result.set_sample (l_frame, 0, l_value)
				Result.set_sample (l_frame, 1, l_value)
				l_frame := l_frame + 1
			end
		end

	audio_holder: detachable SIMPLE_AUDIO
			-- The audio system a device test opened (see `release_audio').

	device_present: BOOLEAN
			-- Did `quiet_output_stream' find a default output device?

	quiet_output_stream (a_rate, a_channels: INTEGER): detachable AUDIO_STREAM
			-- An output stream at `a_rate' on the default device; Void when
			-- there is no output device (after printing SKIPPED) or when the
			-- device refuses the stream (then `device_present' is True).
		local
			l_audio: SIMPLE_AUDIO
		do
			device_present := False
			create l_audio.make
			audio_holder := l_audio
			if attached l_audio.default_output as al_device then
				device_present := True
				Result := l_audio.create_output_stream (al_device, a_rate, a_channels, 16)
			else
				print ("  SKIPPED: no output device%N")
			end
		end

	release_audio
		do
			if attached audio_holder as al_audio then
				al_audio.dispose
				audio_holder := Void
			end
		end

feature {NONE} -- Fixtures

	decode_fixture_floats: ARRAYED_LIST [REAL_32]
			-- Every sample of the MP3 fixture, one-shot, through AUDIO_FLOAT_DECODER.
		do
			Result := decode_floats_of (fixture_path)
		end

	decode_floats_of (a_path: STRING_32): ARRAYED_LIST [REAL_32]
			-- Every sample of channel 0 of the file at `a_path', one-shot, through AUDIO_FLOAT_DECODER.
		local
			d: AUDIO_FLOAT_DECODER
			l_done: BOOLEAN
			k: INTEGER
		do
			create Result.make (90000)
			create d.make
			if d.open (a_path) then
				from until l_done loop
					if attached d.read_float_chunk (4096) as al_chunk then
						from k := 0 until k >= al_chunk.frame_count loop
							Result.extend (al_chunk.item (k, 0))
							k := k + 1
						end
					else
						l_done := True
					end
				end
				d.close
			end
		end

	decode_fixture_samples: ARRAYED_LIST [REAL_64]
			-- Every sample of the MP3 fixture, one-shot, through AUDIO_DECODER.
		local
			d: AUDIO_DECODER
			l_done: BOOLEAN
			k: INTEGER
		do
			create Result.make (90000)
			create d.make
			if d.open (fixture_path) then
				from until l_done loop
					if attached d.read_chunk (4096) as al_chunk then
						from k := 0 until k >= al_chunk.frame_count loop
							Result.extend (al_chunk.sample_at (k, 0))
							k := k + 1
						end
					else
						l_done := True
					end
				end
				d.close
			end
		end

	output_directory: STRING_32
			-- testing/output, created when missing (gitignored).
		local
			l_dir: DIRECTORY
		do
			Result := (create {EXECUTION_ENVIRONMENT}).current_working_path.extended ("testing").extended ("output").name
			create l_dir.make_with_name (Result)
			if not l_dir.exists then
				l_dir.recursive_create_dir
			end
		end

	platform_name: STRING
			-- The operating system this run is on.
		local
			l_platform: PLATFORM
		do
			create l_platform
			if l_platform.is_windows then
				Result := "windows"
			elseif l_platform.is_mac then
				Result := "macos"
			else
				Result := "linux"
			end
		end

	finished_count: INTEGER

	fixture_path: STRING_32
			-- The 440 Hz MP3, by an absolute path.
		do
			Result := (create {EXECUTION_ENVIRONMENT}).current_working_path.extended ("testing").extended ("fixtures").extended ("tone_440_2s.mp3").name
		end

	mp4_fixture_path: STRING_32
			-- The 440 Hz tone as AAC in an MP4 beside a video track, by an absolute path.
		do
			Result := (create {EXECUTION_ENVIRONMENT}).current_working_path.extended ("testing").extended ("fixtures").extended ("tone_440_2s.mp4").name
		end

end
