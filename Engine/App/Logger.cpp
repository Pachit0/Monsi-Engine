#include "MonsiPch.h"
#include "spdlog/sinks/stdout_color_sinks.h"
#include "spdlog/sinks/basic_file_sink.h"

namespace Monsi {

	Reference<spdlog::logger> Log::s_EngineLogger;
	Reference<spdlog::logger> Log::s_ClientLogger;

	void Log::Init() {
		spdlog::set_pattern("[%H:%M:%S] [%^%l%$] [thread %t] %v");

		auto engine_sink = CreateReference<spdlog::sinks::stdout_color_sink_mt>();
		auto file_sink = CreateReference<spdlog::sinks::basic_file_sink_mt>("../Engine/Latest.log", true);
		std::vector<spdlog::sink_ptr> sinks{ engine_sink, file_sink };

		s_EngineLogger = CreateReference<spdlog::logger>("MONSI", sinks.begin(), sinks.end());
		s_EngineLogger->set_level(spdlog::level::trace);

		s_ClientLogger = CreateReference<spdlog::logger>("SANDBOX_APP", sinks.begin(), sinks.end());
		s_ClientLogger->set_level(spdlog::level::trace);
	}

}