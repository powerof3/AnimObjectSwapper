#include "Util.h"

namespace util
{
	void SanitizePath(std::string& a_string)
	{
		a_string = REX::STR::TO_LOWER(a_string);

		static const boost::regex slashPattern(R"(/+|\\+)");
		static const boost::regex leadingSlashPattern(R"(^\\+)");
		static const boost::regex meshesPattern(R"(.*?[^\s]meshes\\|^meshes\\)");

		a_string = boost::regex_replace(a_string, slashPattern, R"(\)");
		a_string = boost::regex_replace(a_string, leadingSlashPattern, "");
		a_string = boost::regex_replace(a_string, meshesPattern, "");
	}

	static StringMap<const RE::TESFile*> fileCache;
	
	RE::FormID LookupFormID(RE::FormID a_rawFormID, std::string_view a_modName)
	{
		auto [it, result] = fileCache.try_emplace(a_modName, nullptr);
		if (result) {
			it->second = RE::TESDataHandler::GetSingleton()->LookupModByName(a_modName);
		}

		const auto file = it->second;
		if (!file || file->compileIndex == 0xFF) {
			return 0;
		}

		RE::FormID formID = file->compileIndex << (3 * 8);
		formID += file->smallFileCompileIndex << ((1 * 8) + 4);
		formID += a_rawFormID & (file->IsLight() ? 0xFFF : 0xFFFFFF);

		return formID;
	}

	void ClearFileCache()
	{
		free_container(fileCache);
	}

	std::pair<RE::FormID, RE::TESForm*> GetFormWithID(const std::string& a_str, bool a_resolveForm)
	{
		if (const auto splitID = REX::STR::SPLIT(a_str, "~"); splitID.size() == 2) {
			RE::FormID resolvedID;

			const auto  formID = REX::STR::TO_NUM<RE::FormID>(splitID[0], true);
			const auto& modName = splitID[1];
			if (g_mergeMapperInterface) {
				const auto [mergedModName, mergedFormID] = g_mergeMapperInterface->GetNewFormID(modName.c_str(), formID);
				resolvedID = LookupFormID(mergedFormID, mergedModName);
			} else {
				resolvedID = LookupFormID(formID, modName);
			}

			return { resolvedID, (a_resolveForm && resolvedID != 0) ? RE::TESForm::LookupByID(resolvedID) : nullptr };
		}
		if (REX::STR::IS_ONLY_HEX(a_str, true)) {
			const auto formID = REX::STR::TO_NUM<RE::FormID>(a_str, true);
			const auto form = RE::TESForm::LookupByID(formID);
			return { form ? formID : static_cast<RE::FormID>(0), form };
		}
		if (const auto form = RE::TESForm::LookupByEditorID(a_str)) {
			return { form->GetFormID(), form };
		}
		return {};
	}

	RE::FormID GetFormID(const std::string& a_str)
	{
		return GetFormWithID(a_str, false).first;
	}

	RE::FormID GetANIOFormID(const std::string& a_str)
	{
		const auto& [formID, form] = GetFormWithID(a_str, true);
		return form && form->Is(RE::FormType::AnimatedObject) ? formID : static_cast<RE::FormID>(0);
	}

	FormIDOrSet GetSwapFormID(const std::string& a_str)
	{
		if (a_str.contains(",")) {
			FormIDSet  set;
			const auto IDStrs = REX::STR::SPLIT(a_str, ",");
			set.reserve(IDStrs.size());
			for (auto& IDStr : IDStrs) {
				if (auto formID = GetANIOFormID(IDStr); formID != 0) {
					set.emplace_back(formID);
				} else {
					REX::ERROR("\t\t\tfailed to process {} (SWAP formID not found or not an AnimObject)", IDStr);
				}
			}
			std::ranges::sort(set);
			const auto dupes = std::ranges::unique(set);
			set.erase(dupes.begin(), dupes.end());
			return set;
		} else {
			return GetANIOFormID(a_str);
		}
	}

	FormIDOrderedSet GetANIOFormIDOrderedSet(const std::string& a_str)
	{
		FormIDOrderedSet set;
		if (a_str.contains(",")) {
			const auto IDStrs = REX::STR::SPLIT(a_str, ",");
			for (auto& IDStr : IDStrs) {
				if (auto formID = GetANIOFormID(IDStr); formID != 0) {
					set.emplace(formID);
				} else {
					REX::ERROR("\t\t\tfailed to process {} (formID not found or not an AnimObject)", IDStr);
				}
			}
		} else if (auto formID = GetANIOFormID(a_str); formID != 0) {
			set.emplace(formID);
		}
		return set;
	}

	RE::TESForm* GetLocationOrCell(const RE::Actor* a_actor)
	{
		RE::TESForm* locOrCell = nullptr;
		if (a_actor) {
			if (const auto location = a_actor->GetCurrentLocation()) {
				locOrCell = location;
			} else {
				locOrCell = a_actor->GetParentCell();
			}
		}
		return locOrCell;
	}

	bool ContainsKeywordString(const RE::BGSKeywordForm* a_keywordForm, std::string_view a_str)
	{
		if (!a_keywordForm) {
			return false;
		}
		bool result = false;
		a_keywordForm->ForEachKeyword([&](RE::BGSKeyword* a_keyword) {
			if (result = a_keyword && icontains_fast(a_keyword->formEditorID, a_str); result) {
				return RE::BSContainer::ForEachResult::kStop;
			}
			return RE::BSContainer::ForEachResult::kContinue;
		});
		return result;
	}
}
