#pragma once
#include <array>
#include <string>
#include <vector>
#include <cstdint>

struct SeedStructSimple {
	int seed_id;
	uint8_t star_num;
	uint8_t resource_index;
	SeedStructSimple(): seed_id(0),star_num(0),resource_index(0) {}
	SeedStructSimple(int seed_id,uint8_t star_num,uint8_t resource_index): seed_id(seed_id),star_num(star_num),resource_index(resource_index) {}
};

struct SeedStruct {
	int seed_id;
	uint8_t star_num;
	uint8_t resource_index;
	bool is_combat_mode;
	uint8_t initial_colonize_index;
	uint8_t max_density_index;
	uint8_t initial_growth_index;
	uint8_t growth_speed_factor_index;
	// 默认值对应和平模式和游戏默认黑雾档位。
	SeedStruct(): SeedStruct(0,0,0) {}
	SeedStruct(int seed_id,uint8_t star_num,uint8_t resource_index):
		SeedStruct(seed_id,star_num,resource_index,false,0,0,0,0) {}
	SeedStruct(int seed_id,uint8_t star_num,uint8_t resource_index,bool is_combat_mode,
		uint8_t initial_colonize_index,uint8_t max_density_index,uint8_t initial_growth_index,uint8_t growth_speed_factor_index):
		seed_id(seed_id),star_num(star_num),resource_index(resource_index),is_combat_mode(is_combat_mode),
		initial_colonize_index(initial_colonize_index),max_density_index(max_density_index),
		initial_growth_index(initial_growth_index),growth_speed_factor_index(growth_speed_factor_index) {}
	SeedStruct(const SeedStructSimple& seed): SeedStruct(seed.seed_id,seed.star_num,seed.resource_index) {}
};

struct PlanetData {
	int star_index;
	int planet_index;
	std::string name_enus;
	std::string name_zhcn;
	std::string type;
	int base_num = 0;
	int type_id;
	uint8_t singularity;
	bool is_gas;
	int seed;
	float lumino;
	float wind;
	float radius;
	int liquid;
	int dsp_level;
	float raw_dsp_degree;
	float enhance_dsp_degree;
	float obliquity = 0.0f;
	float land_percent = 0.0f;
	std::array<double,3> pos_m = {};
	std::array<double,3> pos_ly = {};
	std::vector<std::string> singularity_str = std::vector<std::string>();
	std::array<uint16_t,14> veins_point = {};
	std::array<uint64_t,14> veins_amount = {};
	std::array<float,3> gas_veins = {};
	std::vector<PlanetData> moons = std::vector<PlanetData>();
};

struct StarData {
	int star_index;
	std::string name_enus;
	std::string name_zhcn;
	std::string type;
	int nest_num = 0;
	int base_num = 0;
	int type_id;
	int seed;
	float dyson_lumino;
	float dyson_radius;
	float distance;
	std::array<uint16_t,14> veins_point = {};
	std::array<uint64_t,14> veins_amount = {};
	std::array<float,3> gas_veins = {};
	std::array<int,3> liquid = {};
	std::array<double,3> pos_m = {};
	std::array<double,3> pos_ly = {};
	std::vector<PlanetData> planets;
};

struct GalaxyData {
	int seed_id;
	uint8_t star_num;
	uint8_t resource_index;
	float resource_rate;
	int nest_num = 0;
	int base_num = 0;
	std::array<uint16_t,14> veins_point = {};
	std::array<uint64_t,14> veins_amount = {};
	std::array<float,3> gas_veins = {};
	std::array<int,3> liquid = {};
	std::vector<StarData> stars;
};

struct GalaxyDataSimple {
	int seed_id;
	uint8_t star_num;
	uint8_t resource_index;
	std::array<uint8_t,18> star_type_num = {};
	std::array<uint16_t,23> planet_type_num = {};
	std::array<uint16_t,14> veins_point = {};
	std::array<uint64_t,14> veins_amount = {};
};
