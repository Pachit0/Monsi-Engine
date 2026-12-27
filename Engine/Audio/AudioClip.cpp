#include "MonsiPch.h"
#include "AudioClip.h"
#include "AudioInternals.h"

namespace Monsi {

	AudioClip::AudioClip(const std::string& filepath)
		: m_FilePath(filepath), m_Data(std::make_unique<AudioClipData>()) {

		SoLoud::result res = m_Data->Wav.load(filepath.c_str());
		if (res == SoLoud::SO_NO_ERROR) {
			m_Data->Loaded = true;
		}
		else {
			ENGINE_LOG_ERROR("Failed to load audio clip: {}", filepath);
		}
	}

	AudioClip::~AudioClip() = default;
	AudioClip::AudioClip(AudioClip&&) noexcept = default;
	AudioClip& AudioClip::operator=(AudioClip&&) noexcept = default;

	bool AudioClip::IsValid() const {
		return m_Data && m_Data->Loaded;
	}

	float AudioClip::GetLengthSeconds() const {
		return IsValid() ? static_cast<float>(m_Data->Wav.getLength()) : 0.0f;
	}

	Reference<AudioClip> AudioClip::Create(const std::string& filepath) {
		return CreateReference<AudioClip>(filepath);
	}

}
