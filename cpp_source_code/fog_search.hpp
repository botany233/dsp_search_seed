#pragma once
#include <bitset>
#include "DSPGen.hpp"

// One cache per search worker, reset for every seed/star-count/difficulty snapshot.
// The ordinary resource-only search never constructs any stars with this generator.
class FogSearchCache {
	SeedStruct seed;
	GalaxyClass galaxy;
	bool stars_ready = false;
	bool layout_ready = false;
	std::bitset<64> relays_ready;
public:
	void reset(const SeedStruct& settings,const SeedStructSimple& input) {
		seed = settings;
		seed.seed_id = input.seed_id;
		seed.star_num = input.star_num;
		seed.resource_index = input.resource_index;
		stars_ready = layout_ready = false;
		relays_ready.reset();
	}
	int hives(int s) {
		if(!seed.is_combat_mode) return 0;
		if(!stars_ready) {
			galaxy.CreateStars(seed);
			stars_ready = true;
		}
		return galaxy.stars[s].nest_num;
	}
	int bases(int s,int p) {
		if(!hives(s)) return 0;
		if(!layout_ready) {
			galaxy.CreatePlanetLayout();
			layout_ready = true;
		}
		auto& star = galaxy.stars[s];
		if(!relays_ready.test(s)) {
			galaxy.CreateInitialRelays(star);
			relays_ready.set(s);
		}
		return star.planets[p].base_num;
	}
};
