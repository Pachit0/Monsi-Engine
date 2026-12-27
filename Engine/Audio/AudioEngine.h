#pragma once

#include "AudioClip.h"
#include <memory>
#include <cstdint>

namespace Monsi {

	using AudioHandle = uint32_t;

	class AudioEngine {
	public:
		static void Init();
		static void Shutdown();

		static AudioHandle PlaySound2D(const Reference<AudioClip>& clip, float volume = 1.0f, float pan = 0.0f, float speed = 1.0f, bool loop = false);
		static void Stop(AudioHandle handle);

		static void SetPaused(AudioHandle handle, bool paused);
		static bool IsPaused(AudioHandle handle);
		static bool IsPlaying(AudioHandle handle);

		static void SetPauseAll(bool paused);
		static void SetVolume(AudioHandle handle, float volume);
		static void SetPan(AudioHandle handle, float pan);
		static void SetRelativePlaySpeed(AudioHandle handle, float speed);
		static void SetLooping(AudioHandle handle, bool loop);
	};

}
