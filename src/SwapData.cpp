#include "SwapData.h"

namespace AnimObjectSwap
{
	std::uint64_t SwapAnioData::Input::GenerateHash() const
	{
		std::uint64_t seed = 0;
		boost::hash_combine(seed, record);
		return seed;
	}

	SwapTargets SwapAnioData::make_targets(const FormIDOrSet& a_id)
	{
		if (const auto formID = std::get_if<RE::FormID>(&a_id)) {
			return RE::TESForm::LookupByID<RE::TESObjectANIO>(*formID);
		}

		const auto&                     ids = std::get<FormIDSet>(a_id);
		std::vector<RE::TESObjectANIO*> targets;
		targets.reserve(ids.size());
		for (const auto id : ids) {
			if (const auto anio = RE::TESForm::LookupByID<RE::TESObjectANIO>(id)) {
				targets.push_back(anio);
			}
		}
		return targets;
	}

	SwapAnioData::SwapAnioData(const FormIDOrSet& a_id, const Input& a_input) :
		targets(make_targets(a_id)),
		chance(a_input.chance),
		entryHash(a_input.GenerateHash())
	{}

	SwapAnioData::SwapAnioData(const SwapAnioData& a_other, RE::FormID a_id) :
		targets(RE::TESForm::LookupByID<RE::TESObjectANIO>(a_id)),
		chance(a_other.chance),
		entryHash(a_other.entryHash),
		fileIndex(a_other.fileIndex),
		recordIndex(a_other.recordIndex)
	{}

	RE::TESObjectANIO* SwapAnioData::GetSwapAnio(const RE::Actor* a_actor, const RE::TESObjectANIO* a_animObject) const
	{
		AOS_RNG rng(chance);
		if (!chance.PassedChance(rng, a_actor, a_animObject, entryHash)) {
			return nullptr;
		}

		if (const auto target = std::get_if<RE::TESObjectANIO*>(&targets)) {
			return *target;
		}

		if (const auto& set = std::get<std::vector<RE::TESObjectANIO*>>(targets); !set.empty()) {  // return random element from set
			rng.Seed(a_actor, a_animObject, entryHash);
			return set[rng.Generate<std::size_t>(0, set.size() - 1)];
		}

		return nullptr;
	}

	void SwapAnioData::GetForms(const std::string& a_str, std::function<void(RE::FormID, SwapAnioData&&)> a_func)
	{
		constexpr auto swap_empty = [](const FormIDOrSet& a_set) {
			if (const auto formID = std::get_if<RE::FormID>(&a_set); formID) {
				return *formID == 0;
			}
			return std::get<FormIDSet>(a_set).empty();
		};

		const auto formPair = REX::STR::SPLIT(a_str, "|");
		if (formPair.size() < 2) {
			REX::ERROR("\t\t\t\tfail : [{}] (invalid entry)", a_str);
			return;
		}

		const RNGParams chance(formPair.size() > 2 ? formPair[2] : std::string{});
		const Input     input{ chance, a_str };

		if (const auto baseFormID = util::GetANIOFormID(formPair[0]); baseFormID != 0) {
			if (const auto swapFormID = util::GetSwapFormID(formPair[1]); !swap_empty(swapFormID)) {
				a_func(baseFormID, SwapAnioData(swapFormID, input));
			} else {
				REX::ERROR("\t\t\t\tfail : [{}] (SWAP formID not found or not an AnimObject)", a_str);
			}
		} else if (const auto baseFormIDs = util::GetANIOFormIDOrderedSet(formPair[0]); !baseFormIDs.empty()) {
			if (auto swapFormIDs = util::GetANIOFormIDOrderedSet(formPair[1]); !swapFormIDs.empty()) {
				// assign each baseFormID the same swapFormID
				if (swapFormIDs.size() == 1) {
					const SwapAnioData swapAnioData(*swapFormIDs.begin(), input);
					for (const auto itBaseFormID : baseFormIDs) {
						a_func(itBaseFormID, SwapAnioData(swapAnioData));
					}
					// randomly assign each baseFormID to a unique swapFormID
				} else if (swapFormIDs.size() >= baseFormIDs.size()) {
					const SwapAnioData objectData(FormIDSet{}, input);

					auto rng = AOS_RNG(chance, objectData.entryHash);
					for (const auto itBaseFormID : baseFormIDs) {
						const auto setEnd = std::distance(swapFormIDs.begin(), swapFormIDs.end()) - 1;
						const auto randIt = rng.Generate<std::int64_t>(0, setEnd);
						if (auto swapFormID = swapFormIDs.extract(*std::next(swapFormIDs.begin(), randIt))) {
							a_func(itBaseFormID, SwapAnioData(objectData, swapFormID.value()));
						}
					}
				} else {
					REX::ERROR("\t\t\t\tfail : [{}] (SWAP formID set size must be 1 OR equal/greater than BASE formID set size)", a_str);
				}
			} else {
				REX::ERROR("\t\t\t\tfail : [{}] (SWAP formID set not found or not AnimObjects)", a_str);
			}
		} else {
			REX::ERROR("\t\t\t\tfail : [{}] (BASE formID not found or not an AnimObject)", a_str);
		}
	}
}
