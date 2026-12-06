#include "Manager.h"

namespace AnimObjectSwap
{
	struct detail
	{
		template <class T>
		static void sort_entries(std::vector<T>& a_vec)
		{
			std::ranges::stable_sort(a_vec, std::ranges::greater{}, &SwapAnioData::fileIndex);
			a_vec.shrink_to_fit();
		}

		template <class T>
		static void sort_entries(ConditionalData<T>& a_map)
		{
			a_map.sort([](const auto& a_lhs, const auto& a_rhs) {
				return a_lhs.first->fileIndex > a_rhs.first->fileIndex;
			});
			a_map.shrink_to_fit();
		}
	};

	void AnioEntries::Sort()
	{
		detail::sort_entries(conditionalSwaps);
		detail::sort_entries(swaps);
	}

	void Manager::LoadForms()
	{
		REX::INFO("{:*^30}", "INI");

		std::vector<std::string> configs = distribution::get_configs(R"(Data\AnimObjectSwapper)", "_ANIO"sv);

		if (configs.empty()) {
			if (ShowOldFolderWarning("AnimObject Swapper", "AnimObjectSwapper", "_ANIO")) {
				return;
			}

			REX::WARN("No .ini files with _ANIO suffix were found in Data\\AnimObjectSwapper folder, aborting...");
			return;
		}

		REX::INFO("{} matching inis found...", configs.size());

		std::uint32_t            fileIndex = 0;
		std::vector<std::string> records{}; // store non conditional swaps for conflict logging

		for (auto& path : configs) {
			fileIndex++;

			REX::INFO("INI : {}", path);

			CSimpleIniA ini;
			ini.SetUnicode();
			ini.SetMultiKey();
			ini.SetAllowKeyOnly();

			if (const auto rc = ini.LoadFile(path.c_str()); rc < 0) {
				REX::ERROR("\tcouldn't read INI");
				continue;
			}

			CSimpleIniA::TNamesDepend sections;
			ini.GetAllSections(sections);
			sections.sort(CSimpleIniA::Entry::LoadOrder());

			for (auto& [_section, comment, keyOrder] : sections) {
				std::string section = _section;

				CSimpleIniA::TNamesDepend values;
				ini.GetAllKeys(section.c_str(), values);
				values.sort(CSimpleIniA::Entry::LoadOrder());

				if (values.empty()) {
					continue;
				}

				if (section.contains('|')) {
					auto splitSection = REX::STR::SPLIT(section, "|");  // [ANIO|conditions|traits]
					auto conditions = REX::STR::SPLIT(splitSection[1], ",");

					REX::INFO("\treading [{}] : {} conditions", section, conditions.size());

					const auto processedConditions = std::make_shared<const ConditionFilters>(
						std::move(conditions),
						splitSection.size() > 2 ? splitSection[2] : std::string{},  // traits
						fileIndex);

					REX::INFO("\t\t\t{} anim object swaps found", values.size());
					for (const auto& key : values) {
						SwapAnioData::GetForms(key.pItem, [&](const RE::FormID a_baseID, SwapAnioData&& a_swapData) {
							a_swapData.fileIndex = fileIndex;
							entryMap[a_baseID].conditionalSwaps[processedConditions].push_back(std::move(a_swapData));
						});
					}
				} else {
					REX::INFO("\treading [{}]", section);
					REX::INFO("\t\t\t{} anim object swaps found", values.size());
					for (const auto& key : values) {
						const auto  recordIndex = static_cast<std::uint32_t>(records.size());
						const auto& record = records.emplace_back(key.pItem);
						SwapAnioData::GetForms(record, [&](const RE::FormID a_baseID, SwapAnioData&& a_swapData) {
							a_swapData.fileIndex = fileIndex;
							a_swapData.recordIndex = recordIndex;
							entryMap[a_baseID].swaps.push_back(std::move(a_swapData));
						});
					}
				}
			}
		}

		util::ClearFileCache();

		for (auto& entries : entryMap | std::views::values) {
			entries.Sort();
		}

		REX::INFO("{:*^30}", "RESULT");
		LogResults();

		REX::INFO("{:*^30}", "CONFLICTS");
		LogConflicts(configs, records);

		REX::INFO("{:*^30}", "END");
	}

	void Manager::LogResults() const
	{
		const auto log_entry = [](RE::FormID a_baseID, std::size_t a_count) {
			if (const auto base = RE::TESForm::LookupByID<RE::TESObjectANIO>(a_baseID)) {
				REX::INFO("\t{} [{:X}] : {} swaps", base->GetFormEditorID(), a_baseID, a_count);
			} else {
				REX::INFO("\t[{:X}] : {} swaps", a_baseID, a_count);
			}
		};

		const auto swapCount = std::ranges::count_if(entryMap | std::views::values, [](const auto& a_entries) { return !a_entries.swaps.empty(); });
		REX::INFO("{} anim object swaps", swapCount);
		for (const auto& [baseID, entries] : entryMap) {
			if (!entries.swaps.empty()) {
				log_entry(baseID, entries.swaps.size());
			}
		}

		const auto conditionalCount = std::ranges::count_if(entryMap | std::views::values, [](const auto& a_entries) { return !a_entries.conditionalSwaps.empty(); });
		REX::INFO("{} conditional anim object swaps", conditionalCount);
		for (const auto& [baseID, entries] : entryMap) {
			if (!entries.conditionalSwaps.empty()) {
				std::size_t size = 0;
				for (const auto& swapDataVec : entries.conditionalSwaps | std::views::values) {
					size += swapDataVec.size();
				}
				log_entry(baseID, size);
			}
		}
	}

	void Manager::LogConflicts(const std::vector<std::string>& a_configs, const std::vector<std::string>& a_records) const
	{
		bool hasConflicts = false;

		for (const auto& [conditionalSwaps, swaps] : entryMap | std::views::values) {
			const auto& swapDataVec = swaps;
			if (swapDataVec.size() > 1) {
				const auto& winningRecord = swapDataVec.front();
				if (winningRecord.chance != 100) {  // ignore if winning record is randomized
					continue;
				}
				hasConflicts = true;
				const auto winningForm = REX::STR::SPLIT(a_records[winningRecord.recordIndex], "|");
				REX::WARN("\t{}", winningForm[0]);
				REX::WARN("\t\twinning swap : {} ({})", winningForm[1], a_configs[winningRecord.fileIndex - 1]);
				REX::WARN("\t\t{} conflicts", swapDataVec.size() - 1);
				for (auto it = swapDataVec.begin() + 1; it != swapDataVec.end(); ++it) {
					const auto& losingLine = a_records[it->recordIndex];
					REX::WARN("\t\t\t{} ({})", losingLine.substr(losingLine.find('|') + 1), a_configs[it->fileIndex - 1]);
				}
			}
		}

		if (!hasConflicts) {
			REX::INFO("\tNo conflicts found");
		} else {
			RE::ConsoleLog::GetSingleton()->Print("[AOS] Conflicts found, check po3_AnimObjectSwapper.log in %s for more info\n", SKSE::log::log_directory()->string().c_str());
		}
	}

	RE::TESObjectANIO* Manager::GetSwappedAnimObject(RE::TESObjectREFR* a_user, RE::TESObjectANIO* a_animObject) const
	{
		const auto it = entryMap.find(a_animObject->GetFormID());
		if (it == entryMap.end()) {
			return a_animObject;
		}

		const auto& [conditionalSwaps, swaps] = it->second;
		const auto  actor = a_user ? a_user->As<RE::Actor>() : nullptr;

		if (actor && !conditionalSwaps.empty()) {
			const ConditionalInput input(actor);
			for (const auto& [filters, swapDataVec] : conditionalSwaps) {
				if (input.IsValid(*filters)) {
					for (const auto& swapData : swapDataVec) {
						if (const auto swapAnio = swapData.GetSwapAnio(actor, a_animObject)) {
							return swapAnio;
						}
					}
				}
			}
		}

		for (const auto& swapData : swaps) {
			if (const auto swapAnio = swapData.GetSwapAnio(actor, a_animObject)) {
				return swapAnio;
			}
		}

		return a_animObject;
	}

	bool Manager::ShowOldFolderWarning(std::string_view a_mod, std::string_view a_folder, std::string_view a_suffix)
	{
		auto oldConfigs = distribution::get_configs(R"(Data\)", a_suffix);
		if (!oldConfigs.empty()) {
			class ResultCallback : public RE::IMessageBoxCallback
			{
			public:
				void operator()(std::uint8_t a_button) override
				{
					if (a_button == 1) {
						REX::W32::TerminateProcess(REX::W32::GetCurrentProcess(), EXIT_FAILURE);  // Main->quitGame has a weird delay
					}
				}
			};

			const auto count = oldConfigs.size();
			auto       message = std::format(
				"{}\n\n"
				"Found {} {}.ini config(s) in the Data folder. {} {} only loads configs from Data\\{}.\n\n"
				"Move them to Data\\{}, or install powerofthree's Config Updater (MO2 plugin or Vortex extension) to move them automatically.",
				a_mod, count, a_suffix, a_mod, Version::NAME, a_folder, a_folder);

			REX::WARN("{}: {} {} INI(s) in Data not loaded. Move them to Data\\{}:", a_mod, count, a_suffix, a_folder);
			for (const auto& config : oldConfigs) {
				REX::WARN("\t{}", config);
			}

			RE::BSString               gameMessage{ message };
			RE::BSTArray<RE::BSString> buttons{ *"sOk"_gs, *"sExitGameAffirm"_gs };

			const RE::BSTSmartPointer<RE::IMessageBoxCallback> callback{ RE::make_smart<ResultCallback>() };
			RE::MessageBoxMenu::Create(gameMessage, callback, 0, RE::WARNING_TYPES::kInGameMessage, RE::UI_DEPTH_PRIORITY::kMessage, buttons);

			return true;
		}

		return false;
	}
}
