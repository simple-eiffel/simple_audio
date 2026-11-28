note
	description: "[
		Interleaved 32-bit IEEE float samples (simple_audio 1.2.0): what
		AUDIO_FLOAT_DECODER hands out, and what a float WAV file holds.
		Unlike AUDIO_BUFFER, which keeps integer samples in the range -1 to 1
		and clamps what is stored, nothing here is clamped or rounded: a
		sample of 1.5 stays 1.5 in memory and in the file. Samples are
		stored in the native byte order, which is little-endian on every
		platform the library builds for, so the memory is also what a WAV
		data chunk holds.
	]"

class
	AUDIO_FLOAT_BUFFER

create
	make

feature {NONE} -- Initialization

	make (a_frames, a_channels, a_sample_rate: INTEGER)
			-- A silent buffer of `a_frames' frames.
		require
			frames_not_negative: a_frames >= 0
			channels_positive: a_channels > 0 and a_channels <= 8
			rate_positive: a_sample_rate > 0
			fits_a_wav: a_frames <= Max_samples // a_channels
		do
			frame_count := a_frames
			channels := a_channels
			sample_rate := a_sample_rate
			create data.make ((a_frames * a_channels * 4).max (1))
			data.item.memory_set (0, data.count)
			create last_error.make_empty
		ensure
			frame_count_set: frame_count = a_frames
			channels_set: channels = a_channels
			sample_rate_set: sample_rate = a_sample_rate
			not_saved: not is_saved
		end

feature -- Access

	frame_count: INTEGER
			-- Frames held (one sample per channel in each).

	channels: INTEGER
			-- Samples in one frame.

	sample_rate: INTEGER
			-- Frames per second the samples are meant for.

	data: MANAGED_POINTER
			-- The samples as 32-bit floats, frame after frame, channel after
			-- channel (at least one byte long, even for no frames).

	sample_count: INTEGER
			-- Samples held: `frame_count' times `channels'.
		do
			Result := frame_count * channels
		ensure
			definition: Result = frame_count * channels
		end

	byte_count: INTEGER
			-- Bytes the samples take: 4 for each.
		do
			Result := sample_count * 4
		ensure
			definition: Result = sample_count * 4
		end

	duration: REAL_64
			-- Seconds the frames last at `sample_rate'.
		do
			Result := frame_count / sample_rate
		ensure
			not_negative: Result >= 0.0
		end

	item (a_frame, a_channel: INTEGER): REAL_32
			-- The sample at `a_frame' on `a_channel', as stored.
		require
			frame_valid: a_frame >= 0 and a_frame < frame_count
			channel_valid: a_channel >= 0 and a_channel < channels
		do
			Result := data.read_real_32 ((a_frame * channels + a_channel) * 4)
		end

	peak: REAL_32
			-- The largest absolute sample (0 for no frames); above 1.0 it
			-- would have been clipped by a 16-bit file.
		local
			i: INTEGER
			l_value: REAL_32
		do
			from i := 0 until i >= sample_count loop
				l_value := data.read_real_32 (i * 4).abs
				if l_value > Result then
					Result := l_value
				end
				i := i + 1
			end
		ensure
			not_negative: Result >= 0.0
		end

feature -- Status

	is_saved: BOOLEAN
			-- Did the last `save_to_wav' write the whole file?

	last_error: STRING
			-- Why the last `save_to_wav' failed (empty after a success).

feature -- Element change

	put (a_value: REAL_32; a_frame, a_channel: INTEGER)
			-- Store `a_value' as it is: no clamping, no rounding.
		require
			frame_valid: a_frame >= 0 and a_frame < frame_count
			channel_valid: a_channel >= 0 and a_channel < channels
		do
			data.put_real_32 (a_value, (a_frame * channels + a_channel) * 4)
		ensure
			stored: item (a_frame, a_channel) = a_value
		end

feature -- Export

	save_to_wav (a_path: READABLE_STRING_GENERAL)
			-- Write the samples as an IEEE float WAV file (format tag 3, 32
			-- bits). One or two channels use the plain float format with its
			-- `fact' chunk; more use WAVE_FORMAT_EXTENSIBLE, which every
			-- reader requires there. `is_saved' tells how it went. The 16-bit
			-- writer, AUDIO_BUFFER.save_to_wav, is a separate path and is
			-- unchanged.
		require
			path_given: not a_path.is_empty
		local
			l_file: RAW_FILE
			l_header: MANAGED_POINTER
			l_format_size, l_header_size: INTEGER
			l_tag, l_extra: INTEGER_16
			l_extensible: BOOLEAN
		do
			is_saved := False
			last_error.wipe_out
			l_extensible := channels > 2
			if l_extensible then
				l_format_size := 40
				l_tag := (0xFFFE).as_integer_16
				l_extra := 22
			else
				l_format_size := 18
				l_tag := 3
				l_extra := 0
			end
				-- RIFF type 12, fmt chunk header 8 + body, fact chunk 12, data header 8
			l_header_size := 12 + 8 + l_format_size + 12 + 8
			create l_header.make (l_header_size)
			put_tag (l_header, "RIFF", 0)
			l_header.put_integer_32_le (l_header_size - 8 + byte_count, 4)
			put_tag (l_header, "WAVE", 8)
			put_tag (l_header, "fmt ", 12)
			l_header.put_integer_32_le (l_format_size, 16)
			l_header.put_integer_16_le (l_tag, 20)
			l_header.put_integer_16_le (channels.as_integer_16, 22)
			l_header.put_integer_32_le (sample_rate, 24)
			l_header.put_integer_32_le (sample_rate * channels * 4, 28)
			l_header.put_integer_16_le ((channels * 4).as_integer_16, 32)
			l_header.put_integer_16_le (32, 34)
			l_header.put_integer_16_le (l_extra, 36)
			if l_extensible then
				l_header.put_integer_16_le (32, 38)
				l_header.put_integer_32_le ((1 |<< channels) - 1, 40)
					-- KSDATAFORMAT_SUBTYPE_IEEE_FLOAT 00000003-0000-0010-8000-00AA00389B71
				l_header.put_integer_32_le (3, 44)
				l_header.put_integer_16_le (0, 48)
				l_header.put_integer_16_le (0x0010, 50)
				l_header.put_natural_8 (0x80, 52)
				l_header.put_natural_8 (0x00, 53)
				l_header.put_natural_8 (0x00, 54)
				l_header.put_natural_8 (0xAA, 55)
				l_header.put_natural_8 (0x00, 56)
				l_header.put_natural_8 (0x38, 57)
				l_header.put_natural_8 (0x9B, 58)
				l_header.put_natural_8 (0x71, 59)
				put_tag (l_header, "fact", 60)
				l_header.put_integer_32_le (4, 64)
				l_header.put_integer_32_le (frame_count, 68)
				put_tag (l_header, "data", 72)
				l_header.put_integer_32_le (byte_count, 76)
			else
				put_tag (l_header, "fact", 38)
				l_header.put_integer_32_le (4, 42)
				l_header.put_integer_32_le (frame_count, 46)
				put_tag (l_header, "data", 50)
				l_header.put_integer_32_le (byte_count, 54)
			end
			create l_file.make_with_name (a_path)
			l_file.open_write
			if l_file.is_open_write then
				l_file.put_managed_pointer (l_header, 0, l_header_size)
				if byte_count > 0 then
					l_file.put_managed_pointer (data, 0, byte_count)
				end
				l_file.close
				is_saved := True
			else
				last_error.append ("Cannot write the file")
			end
		ensure
			error_when_not_saved: not is_saved implies not last_error.is_empty
			no_error_when_saved: is_saved implies last_error.is_empty
		end

feature {NONE} -- Implementation

	Max_samples: INTEGER = 500000000
			-- Samples a buffer may hold (2 GB of floats is the most a WAV data chunk counts).

	put_tag (a_pointer: MANAGED_POINTER; a_tag: STRING; a_at: INTEGER)
			-- Write the four characters of `a_tag' at `a_at'.
		require
			four: a_tag.count = 4
			room: a_at >= 0 and a_at + 4 <= a_pointer.count
		local
			i: INTEGER
		do
			from i := 1 until i > 4 loop
				a_pointer.put_natural_8 (a_tag.item (i).code.as_natural_8, a_at + i - 1)
				i := i + 1
			end
		end

invariant
	channels_positive: channels > 0
	frames_not_negative: frame_count >= 0
	rate_positive: sample_rate > 0
	data_attached: data.count >= byte_count
	error_attached: last_error /= Void

end
