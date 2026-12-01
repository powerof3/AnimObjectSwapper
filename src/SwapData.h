#pragma once

#include "ConditionalData.h"
#include "RNG.h"

namespace AnimObjectSwap
{
	using SwapTargets = std::variant<RE::TESObjectANIO*, std::vector<RE::TESObjectANIO*>>;

	class SwapAnioData
	{
	public:
		struct Input
		{
			[[nodiscard]] std::uint64_t GenerateHash() const;

			RNGParams          chance;
			const std::string& record;
		};

		SwapAnioData() = delete;
		SwapAnioData(const FormIDOrSet& a_id, const Input& a_input);
		SwapAnioData(const SwapAnioData& a_other, RE::FormID a_id);

		[[nodiscard]] RE::TESObjectANIO* GetSwapAnio(const RE::Actor* a_actor, const RE::TESObjectANIO* a_animObject) const;
		static void                      GetForms(const std::string& a_str, std::function<void(RE::FormID, SwapAnioData&&)> a_func);

		// members
		SwapTargets   targets{};
		RNGParams     chance{};
		std::uint64_t entryHash{ 0 };
		std::uint32_t fileIndex{ 0 };
		std::uint32_t recordIndex{ 0 }; // used for logging conflicts

	private:
		static SwapTargets make_targets(const FormIDOrSet& a_id);
	};

	using SwapAnioDataVec = std::vector<SwapAnioData>;
	using SwapAnioDataConditional = ConditionalData<SwapAnioData>;
}
