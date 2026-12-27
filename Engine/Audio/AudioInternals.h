#pragma once
#include <soloud.h>
#include <soloud_wav.h>

namespace Monsi {
	struct AudioClipData {
		SoLoud::Wav Wav;
		bool Loaded = false;
	};
}
