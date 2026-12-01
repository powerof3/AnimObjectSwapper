#pragma once

#include "SwapData.h"

namespace AnimObjectSwap
{
	struct AnioEntries
	{
		void Sort();

		// members
		SwapAnioDataConditional conditionalSwaps;  // [ANIO|conditions|traits]
		SwapAnioDataVec         swaps;             // [ANIO]
	};

	class Manager : public REX::TSingleton<Manager>
	{
	public:
		void LoadForms();

		RE::TESObjectANIO* GetSwappedAnimObject(RE::TESObjectREFR* a_user, RE::TESObjectANIO* a_animObject) const;

	private:
		bool ShowOldFolderWarning(std::string_view a_mod, std::string_view a_folder, std::string_view a_suffix);

		void LogResults() const;
		void LogConflicts(const std::vector<std::string>& a_configs, const std::vector<std::string>& a_records) const;

		// members
		FormIDMap<AnioEntries> entryMap{};
	};
}
