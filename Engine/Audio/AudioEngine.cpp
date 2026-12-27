#include "MonsiPch.h"
#include "AudioEngine.h"
#include "AudioInternals.h"

namespace Monsi {

	static Scope<SoLoud::Soloud> s_Soloud = nullptr;

	void AudioEngine::Init()
	{
		if (s_Soloud) return;

		auto soloud = CreateScope<SoLoud::Soloud>();
		SoLoud::result res = soloud->init(SoLoud::Soloud::CLIP_ROUNDOFF, SoLoud::Soloud::MINIAUDIO);

		if (res != SoLoud::SO_NO_ERROR)
		{
			spdlog::error("Failed to initialize SoLoud audio engine!");
			return;
		}

		s_Soloud = std::move(soloud);
	}

	void AudioEngine::Shutdown()
	{
		if (!s_Soloud) return;

		s_Soloud->deinit();
		s_Soloud.reset();
	}

	AudioHandle AudioEngine::PlaySound2D(const Reference<AudioClip>& clip, float volume, float pan, float speed, bool loop)
	{
		if (!s_Soloud || !clip || !clip->IsValid())
			return 0;

		SoLoud::handle handle = s_Soloud->play(clip->m_Data->Wav, volume, pan);
		s_Soloud->setRelativePlaySpeed(handle, speed);
		s_Soloud->setLooping(handle, loop);
		return static_cast<AudioHandle>(handle);
	}

	void AudioEngine::Stop(AudioHandle handle)
	{
		if (s_Soloud && handle != 0)
			s_Soloud->stop(handle);
	}

	void AudioEngine::SetPaused(AudioHandle handle, bool paused)
	{
		if (s_Soloud && handle != 0)
			s_Soloud->setPause(handle, paused);
	}

	bool AudioEngine::IsPaused(AudioHandle handle)
	{
		if (s_Soloud && handle != 0)
			return s_Soloud->getPause(handle);
		return false;
	}

	bool AudioEngine::IsPlaying(AudioHandle handle)
	{
		if (s_Soloud && handle != 0)
			return s_Soloud->isValidVoiceHandle(handle);
		return false;
	}

	void AudioEngine::SetPauseAll(bool paused)
	{
		if (s_Soloud)
			s_Soloud->setPauseAll(paused);
	}

	void AudioEngine::SetVolume(AudioHandle handle, float volume)
	{
		if (s_Soloud && handle != 0)
			s_Soloud->setVolume(handle, volume);
	}

	void AudioEngine::SetPan(AudioHandle handle, float pan)
	{
		if (s_Soloud && handle != 0)
			s_Soloud->setPan(handle, pan);
	}

	void AudioEngine::SetRelativePlaySpeed(AudioHandle handle, float speed)
	{
		if (s_Soloud && handle != 0)
			s_Soloud->setRelativePlaySpeed(handle, speed);
	}

	void AudioEngine::SetLooping(AudioHandle handle, bool loop)
	{
		if (s_Soloud && handle != 0)
			s_Soloud->setLooping(handle, loop);
	}

}
