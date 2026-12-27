#pragma once

#include <memory>
#include <string>
#include <cstdint>

namespace Monsi {

	struct AudioClipData;
	struct AudioClipSettings {
		float Volume = 1.0f;
		float Pan = 0.0f;
		float RelativePlaySpeed = 1.0f;
		bool Loop = false;
		bool Play = false;
		bool Paused = false;
	};

	class AudioClip {
	public:
		AudioClip(const std::string& filepath);
		~AudioClip();

		AudioClip(const AudioClip&) = delete;
		AudioClip& operator=(const AudioClip&) = delete;
		AudioClip(AudioClip&&) noexcept;
		AudioClip& operator=(AudioClip&&) noexcept;

		bool IsValid() const;
		float GetLengthSeconds() const;
		const std::string& GetPath() const { return m_FilePath; }

		static Reference<AudioClip> Create(const std::string& filepath);
	private:
		friend class AudioEngine;
		std::string m_FilePath;
		Scope<AudioClipData> m_Data;

	};

}
