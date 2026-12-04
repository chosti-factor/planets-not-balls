#include "Atmosphere.h"
#include "Look.h"
#include "Menu.h"
#include "Settings.h"
#include "ShipCamera.h"

#include <spdlog/spdlog.h>

namespace
{
	constexpr REL::Version kSupportedRuntime{ 1, 16, 244, 0 };

	// The previous session's log is kept as PlanetsNotBalls.prev.log, so a test's log survives
	// the next game start.
	void KeepPreviousLog() noexcept
	{
		const auto logs = SFSE::log::log_directory();
		if (!logs) {
			return;
		}
		std::error_code ec;
		const auto      log = *logs / L"PlanetsNotBalls.log";
		if (std::filesystem::exists(log, ec) && std::filesystem::file_size(log, ec) > 0) {
			std::filesystem::copy_file(log, *logs / L"PlanetsNotBalls.prev.log", std::filesystem::copy_options::overwrite_existing, ec);
		}
	}

	bool g_hooksSafe = false;
}

SFSE_PLUGIN_PRELOAD(const SFSE::PreLoadInterface* a_sfse)
{
	KeepPreviousLog();
	SFSE::Init(a_sfse, { .trampoline = true, .trampolineSize = 64 });  // the experimental zoom's three call hooks
	return true;
}

SFSE_PLUGIN_LOAD(const SFSE::LoadInterface* a_sfse)
{
	SFSE::Init(a_sfse);
	if (auto logger = spdlog::default_logger()) {
		logger->flush_on(spdlog::level::warn);
	}
	spdlog::flush_every(std::chrono::seconds(3));

	const auto version = SFSE::GetPluginVersion();
	REX::INFO("Planets, not Balls {}.{}.{}", version.major(), version.minor(), version.patch());

	auto& settings = PNB::Settings::Get();
	settings.Load();

	const auto runtime = a_sfse->RuntimeVersion();
	if (runtime != kSupportedRuntime) {
		REX::CRITICAL("Starfield {} is not supported (this build targets 1.16.244). Nothing will change.", runtime.string());
		return true;
	}

	if (!PNB::ShipCamera::Install()) {
		REX::CRITICAL("No ship camera could be hooked. Nothing will change.");
		return true;
	}
	g_hooksSafe = true;
	PNB::ShipCamera::InstallSetFovHooks();

	if (const auto* messaging = SFSE::GetMessagingInterface()) {
		messaging->RegisterListener([](SFSE::MessagingInterface::Message* a_msg) {
			if (!a_msg) {
				return;
			}
			if (a_msg->type == SFSE::MessagingInterface::kPostLoad) {
				PNB::Menu::Register();  // the F1 settings page, once every plugin is loaded (SFSE Menu Framework is optional)
			} else if (a_msg->type == SFSE::MessagingInterface::kPostDataLoad) {
				if (PNB::Settings::Get().logSettings) {
					PNB::ShipCamera::LogGameSettings();
				}
				PNB::Atmosphere::Tune();
				PNB::Look::Collect();
			}
		});
	}

	PNB::ShipCamera::SetMainThread();
	if (const auto* tasks = SFSE::GetTaskInterface()) {
		tasks->AddPermanentTask([]() {
			if (g_hooksSafe) {
				PNB::ShipCamera::MainThreadFrame();
			}
		});
	} else {
		REX::WARN("SFSE task interface unavailable: the camera won't be put back promptly, and the ship model scale and game INI overrides are off");
	}

	REX::INFO("Loaded");
	return true;
}
