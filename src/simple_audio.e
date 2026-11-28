note
	description: "[
		SIMPLE_AUDIO - Real-time Audio I/O Library for Eiffel

		Main facade for Windows Audio Session API (WASAPI) access.
		Provides device enumeration, audio streaming, and high-level
		playback/recording capabilities.

		Simple Usage (90% of use cases):
			audio: SIMPLE_AUDIO
			create audio.make

			-- One-liner playback!
			audio.play ("music.wav")

			-- One-liner recording!
			audio.record ("output.wav", 5.0)  -- 5 seconds

		Advanced Usage:
			-- List output devices
			across audio.output_devices as d loop
				print (d.name + " vol:" + d.volume.out + "%%N")
			end

			-- Volume control
			if attached audio.default_output as dev then
				dev.set_volume (0.75)
			end

			-- Create playback stream
			if attached audio.default_output as dev then
				if attached audio.create_output_stream (dev, 44100, 2, 16) as stream then
					stream.start
					-- write audio data...
					stream.stop
				end
			end

			-- Player with callbacks
			if attached audio.create_player as player then
				player.set_on_finished (agent on_done)
				player.play_file_async ("sound.wav")
			end
	]"
	author: "Larry Rix"
	date: "$Date$"
	revision: "$Revision$"

class
	SIMPLE_AUDIO

create
	make

feature {NONE} -- Initialization

	make
			-- Initialize audio system.
		do
			initialize_wasapi
			create internal_output_devices.make (10)
			create internal_input_devices.make (10)
			refresh
		ensure
			initialized: is_initialized
		end

feature -- Access

	output_devices: ARRAYED_LIST [AUDIO_DEVICE]
			-- All available output (playback) devices.
		do
			Result := internal_output_devices.twin
		ensure
			result_attached: Result /= Void
		end

	input_devices: ARRAYED_LIST [AUDIO_DEVICE]
			-- All available input (recording) devices.
		do
			Result := internal_input_devices.twin
		ensure
			result_attached: Result /= Void
		end

	default_output: detachable AUDIO_DEVICE
			-- Default output device (Void if none).
		local
			l_handle: POINTER
			l_device: AUDIO_DEVICE
		do
			l_handle := c_get_default_device (Flow_render)
			if l_handle /= default_pointer then
				create l_device.make_from_handle (l_handle, True)
				Result := l_device
			end
		end

	default_input: detachable AUDIO_DEVICE
			-- Default input device (Void if none).
		local
			l_handle: POINTER
			l_device: AUDIO_DEVICE
		do
			l_handle := c_get_default_device (Flow_capture)
			if l_handle /= default_pointer then
				create l_device.make_from_handle (l_handle, False)
				Result := l_device
			end
		end

	output_device_count: INTEGER
			-- Number of output devices.
		do
			Result := internal_output_devices.count
		end

	input_device_count: INTEGER
			-- Number of input devices.
		do
			Result := internal_input_devices.count
		end

feature -- Status

	is_initialized: BOOLEAN
			-- Is audio system initialized?
		do
			Result := c_is_initialized
		end

feature -- High-Level Playback (One-Liners!)

	play (a_path: READABLE_STRING_GENERAL)
			-- Play WAV file synchronously (blocking).
			-- This is the 90% use case - just play a sound!
		require
			path_not_empty: not a_path.is_empty
		local
			l_player: AUDIO_PLAYER
		do
			create l_player.make
			l_player.play_file (a_path)
		end

	play_async (a_path: READABLE_STRING_GENERAL): detachable AUDIO_PLAYER
			-- Play WAV file asynchronously (non-blocking).
			-- Returns player for control, or Void on failure.
			-- Call player.pump regularly to continue playback.
		require
			path_not_empty: not a_path.is_empty
		local
			l_player: AUDIO_PLAYER
		do
			create l_player.make
			l_player.play_file_async (a_path)
			if not l_player.has_error then
				Result := l_player
			end
		end

	create_player: detachable AUDIO_PLAYER
			-- Create player for default output device.
			-- Returns Void if no output device available.
		do
			if attached default_output as dev then
				create Result.make_with_device (dev)
			end
		end

	create_player_for_device (a_device: AUDIO_DEVICE): AUDIO_PLAYER
			-- Create player for specific device.
		require
			device_valid: a_device /= Void and then a_device.is_valid
			device_is_output: a_device.is_output
		do
			create Result.make_with_device (a_device)
		ensure
			result_attached: Result /= Void
		end

feature -- High-Level Recording (One-Liners!)

	record (a_path: READABLE_STRING_GENERAL; a_duration: REAL_64)
			-- Record to WAV file for specified duration.
			-- This is the 90% use case - just record audio!
		require
			path_not_empty: not a_path.is_empty
			duration_positive: a_duration > 0.0
		local
			l_recorder: AUDIO_RECORDER
		do
			create l_recorder.make
			l_recorder.record_to_file (a_path, a_duration)
		end

	create_recorder: detachable AUDIO_RECORDER
			-- Create recorder for default input device.
			-- Returns Void if no input device available.
		do
			if attached default_input as dev then
				create Result.make_with_device (dev)
			end
		end

	create_recorder_for_device (a_device: AUDIO_DEVICE): AUDIO_RECORDER
			-- Create recorder for specific device.
		require
			device_valid: a_device /= Void and then a_device.is_valid
			device_is_input: a_device.is_input
		do
			create Result.make_with_device (a_device)
		ensure
			result_attached: Result /= Void
		end

feature -- Operations

	refresh
			-- Re-enumerate all audio devices.
		local
			i, n: INTEGER
			l_handle: POINTER
			l_device: AUDIO_DEVICE
		do
			internal_output_devices.wipe_out
			internal_input_devices.wipe_out

			-- Enumerate output devices
			n := c_device_count (Flow_render)
			from i := 0 until i >= n loop
				l_handle := c_get_device (Flow_render, i)
				if l_handle /= default_pointer then
					create l_device.make_from_handle (l_handle, True)
					internal_output_devices.extend (l_device)
				end
				i := i + 1
			end

			-- Enumerate input devices
			n := c_device_count (Flow_capture)
			from i := 0 until i >= n loop
				l_handle := c_get_device (Flow_capture, i)
				if l_handle /= default_pointer then
					create l_device.make_from_handle (l_handle, False)
					internal_input_devices.extend (l_device)
				end
				i := i + 1
			end
		end

	create_output_stream (a_device: AUDIO_DEVICE; a_sample_rate, a_channels, a_bits: INTEGER): detachable AUDIO_STREAM
			-- Create output stream for device, at the caller's `a_sample_rate'
			-- and `a_channels' whatever the device mixes at (1.2.0). On Windows
			-- the shared-mode engine converts with AUTOCONVERTPCM and
			-- SRC_DEFAULT_QUALITY (before 1.2.0 a rate other than the device's
			-- was refused and this returned Void); PulseAudio and AudioQueue
			-- convert on their own. Void when the device cannot be opened.
		require
			device_valid: a_device /= Void
			device_is_output: a_device.is_output
			sample_rate_valid: a_sample_rate > 0
			channels_valid: a_channels > 0 and a_channels <= 8
			bits_valid: a_bits = 8 or a_bits = 16 or a_bits = 24 or a_bits = 32
		local
			l_handle: POINTER
		do
			l_handle := c_stream_create (a_device.handle, 1, a_sample_rate, a_channels, a_bits)
			if l_handle /= default_pointer then
				create Result.make_from_handle (l_handle, True, a_sample_rate, a_channels, a_bits)
			end
		end

	create_input_stream (a_device: AUDIO_DEVICE; a_sample_rate, a_channels, a_bits: INTEGER): detachable AUDIO_STREAM
			-- Create input stream for device.
		require
			device_valid: a_device /= Void
			device_is_input: a_device.is_input
			sample_rate_valid: a_sample_rate > 0
			channels_valid: a_channels > 0 and a_channels <= 8
			bits_valid: a_bits = 8 or a_bits = 16 or a_bits = 24 or a_bits = 32
		local
			l_handle: POINTER
		do
			l_handle := c_stream_create (a_device.handle, 0, a_sample_rate, a_channels, a_bits)
			if l_handle /= default_pointer then
				create Result.make_from_handle (l_handle, False, a_sample_rate, a_channels, a_bits)
			end
		end

feature -- Cleanup

	dispose
			-- Release audio system resources.
		do
			c_cleanup
		end

feature {NONE} -- Implementation

	internal_output_devices: ARRAYED_LIST [AUDIO_DEVICE]
	internal_input_devices: ARRAYED_LIST [AUDIO_DEVICE]

	Flow_render: INTEGER = 0
	Flow_capture: INTEGER = 1

	initialize_wasapi
			-- Initialize WASAPI.
		local
			l_ignored: BOOLEAN
		do
			l_ignored := c_init
		end

feature {NONE} -- C externals

	c_init: BOOLEAN
		external
			"C inline use %"audio_bridge.h%""
		alias
			"return (EIF_BOOLEAN)audio_init();"
		end

	c_cleanup
		external
			"C inline use %"audio_bridge.h%""
		alias
			"audio_cleanup();"
		end

	c_is_initialized: BOOLEAN
		external
			"C inline use %"audio_bridge.h%""
		alias
			"return (EIF_BOOLEAN)(g_enumerator != NULL);"
		end

	c_device_count (a_flow: INTEGER): INTEGER
		external
			"C inline use %"audio_bridge.h%""
		alias
			"return (EIF_INTEGER)audio_device_count((int)$a_flow);"
		end

	c_get_device (a_flow, a_index: INTEGER): POINTER
		external
			"C inline use %"audio_bridge.h%""
		alias
			"return (EIF_POINTER)audio_get_device((int)$a_flow, (int)$a_index);"
		end

	c_get_default_device (a_flow: INTEGER): POINTER
		external
			"C inline use %"audio_bridge.h%""
		alias
			"return (EIF_POINTER)audio_get_default_device((int)$a_flow);"
		end

	c_stream_create (a_device: POINTER; a_is_render, a_sample_rate, a_channels, a_bits: INTEGER): POINTER
			-- MARKED `blocking': opening a device waits on the audio service (fleet
			-- rule, simple_onnx `c_create_session'). Safe: the arguments are a native
			-- handle and integers.
		external
			"C blocking inline use %"audio_bridge.h%""
		alias
			"return (EIF_POINTER)audio_stream_create($a_device, (int)$a_is_render, (int)$a_sample_rate, (int)$a_channels, (int)$a_bits);"
		end

invariant
	output_devices_attached: internal_output_devices /= Void
	input_devices_attached: internal_input_devices /= Void

end
