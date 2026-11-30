#pragma once

#include "SwapData.h"

namespace AnimObjectSwap
{
	class Manager : public REX::TSingleton<Manager>
	{
	public:
		void LoadForms();

		RE::TESObjectANIO* GetSwappedAnimObject(RE::TESObjectREFR* a_user, RE::TESObjectANIO* a_animObject);

	private:
		bool ShowOldFolderWarning(std::string_view a_mod, std::string_view a_folder, std::string_view a_suffix);

		
		RE::TESObjectANIO* GetSwappedAnimObjectConditional(RE::Actor* a_actor, const RE::TESObjectANIO* a_animObject) const;

		// members
		FormIDMap<SwapAnioDataVec>         swapAnimObjects{};
		FormIDMap<SwapAnioDataConditional> swapAnimObjectsConditional{};
	};
}
