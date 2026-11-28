note
	description: "[
		Compressed audio as 32-bit float PCM (simple_audio 1.2.0): the same
		chunked, seekable reading as AUDIO_DECODER, but the samples come out
		as interleaved REAL_32 at the file's own rate and channel count, in
		an AUDIO_FLOAT_BUFFER, so nothing is rounded to 16 bits and a decoder
		that overshoots 1.0 is not clipped. The platform's decoder does the
		work (Media Foundation on Windows, Core Audio on macOS, dr_wav and
		dr_mp3 on Linux).

		The end of the file and a failure are told apart: `read_float_chunk'
		returns Void for both, then `is_end_of_stream' says the file ended and
		`has_error' says it did not (`last_error' tells why). One decoder
		belongs to one processor (the reader is not shared).
	]"

class
	AUDIO_FLOAT_DECODER

create
	make

feature {NONE} -- Initialization

	make
		do
			create last_error.make_empty
		end

feature -- Access

	is_open: BOOLEAN
		do
			Result := handle /= default_pointer
		end

	sample_rate: INTEGER
			-- Frames per second of the open file.

	channels: INTEGER
			-- Samples in a frame of the open file.

	bits_per_sample: INTEGER = 32
			-- Every sample is an IEEE float of 32 bits.

	duration_seconds: REAL_64
			-- How long the file plays (0 when the file does not say).

	position_seconds: REAL_64
			-- Where the next chunk starts.
		require
			open: is_open
		do
			Result := c_position (handle) / 1.0e7
		end

feature -- Status

	is_end_of_stream: BOOLEAN
			-- Did the last `read_float_chunk' find the file ended (and not fail)?

	has_error: BOOLEAN
			-- Did the last `open' or `read_float_chunk' fail? `last_error' says why.

	last_error: STRING_32
			-- Why the last `open' or `read_float_chunk' failed (empty otherwise).

feature -- Operations

	open (a_path: READABLE_STRING_GENERAL): BOOLEAN
			-- Open `a_path' for float decoding. True when the platform can decode it.
		require
			closed: not is_open
			path_given: not a_path.is_empty
		local
			l_path: NATIVE_STRING
			l_rate, l_channels: INTEGER
			l_duration: INTEGER_64
		do
			last_error.wipe_out
			is_end_of_stream := False
			has_error := False
			create l_path.make (a_path)
			handle := c_open (l_path.item, $l_rate, $l_channels, $l_duration)
			if handle /= default_pointer then
				sample_rate := l_rate
				channels := l_channels
				duration_seconds := l_duration / 1.0e7
				Result := True
			else
				has_error := True
				last_error := {STRING_32} "Cannot decode " + a_path.to_string_32
			end
		ensure
			open_when_true: Result = is_open
			format_when_open: Result implies (sample_rate > 0 and channels > 0)
			error_when_not_open: not Result implies has_error
			no_error_when_open: Result implies not has_error
		end

	read_float_chunk (a_max_frames: INTEGER): detachable AUDIO_FLOAT_BUFFER
			-- Up to `a_max_frames' more frames. Void at the end of the file
			-- (`is_end_of_stream') and on a failure (`has_error').
		require
			open: is_open
			positive: a_max_frames > 0
		local
			l_bytes: MANAGED_POINTER
			l_got, l_status, l_frames: INTEGER
			l_buffer: AUDIO_FLOAT_BUFFER
		do
			is_end_of_stream := False
			has_error := False
			last_error.wipe_out
			create l_bytes.make (a_max_frames * channels * 4)
			l_status := c_read (handle, l_bytes.item, l_bytes.count, $l_got)
			l_frames := l_got // (channels * 4)
			if l_status = 1 and l_frames > 0 then
				create l_buffer.make (l_frames, channels, sample_rate)
				l_buffer.data.item.memory_copy (l_bytes.item, l_frames * channels * 4)
				Result := l_buffer
			elseif l_status = 0 then
				is_end_of_stream := True
			else
				has_error := True
				last_error := {STRING_32} "decoding failed"
			end
		ensure
			bounded: attached Result as al_r implies (al_r.frame_count >= 1 and al_r.frame_count <= a_max_frames)
			format: attached Result as al_r implies (al_r.channels = channels and al_r.sample_rate = sample_rate)
			one_outcome: (attached Result) = (not is_end_of_stream and not has_error)
		end

	seek (a_seconds: REAL_64): BOOLEAN
			-- Continue from `a_seconds' into the file. True when it moved.
		require
			open: is_open
			in_file: a_seconds >= 0.0
		do
			Result := c_seek (handle, (a_seconds * 1.0e7).truncated_to_integer_64) = 1
			if Result then
				is_end_of_stream := False
				has_error := False
				last_error.wipe_out
			end
		end

	close
		do
			if handle /= default_pointer then
				c_close (handle)
				handle := default_pointer
			end
		ensure
			closed: not is_open
		end

feature {NONE} -- Implementation

	handle: POINTER

	c_open (a_path, a_rate, a_channels, a_duration: POINTER): POINTER
			-- MARKED `blocking': opening a file reads and probes it, and a collection
			-- waits for every thread in an unmarked C call (fleet rule, simple_onnx
			-- `c_create_session'). Safe: the path is NATIVE_STRING memory and the three
			-- results are addresses of locals, no Eiffel object.
		external "C blocking inline use %"audio_mf.h%""
		alias "return audio_mf_open((const wchar_t*)$a_path, (int*)$a_rate, (int*)$a_channels, (LONGLONG*)$a_duration, 1);"
		end

	c_read (a_handle, a_out: POINTER; a_cap: INTEGER; a_got: POINTER): INTEGER
			-- MARKED `blocking': decoding takes time (see `c_open'). Safe: `a_out' is
			-- MANAGED_POINTER memory and `a_got' the address of a local.
		external "C blocking inline use %"audio_mf.h%""
		alias "return audio_mf_read($a_handle, (unsigned char*)$a_out, $a_cap, (int*)$a_got);"
		end

	c_seek (a_handle: POINTER; a_at: INTEGER_64): INTEGER
			-- MARKED `blocking': a seek reads from the file (see `c_open').
		external "C blocking inline use %"audio_mf.h%""
		alias "return audio_mf_seek($a_handle, (LONGLONG)$a_at);"
		end

	c_position (a_handle: POINTER): INTEGER_64
		external "C inline use %"audio_mf.h%""
		alias "return (EIF_INTEGER_64)audio_mf_position($a_handle);"
		end

	c_close (a_handle: POINTER)
		external "C inline use %"audio_mf.h%""
		alias "audio_mf_close($a_handle);"
		end

invariant
	last_error_attached: last_error /= Void
	end_or_error_not_both: not (is_end_of_stream and has_error)

end
