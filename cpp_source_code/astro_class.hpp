// Original 2022 Copyright https://github.com/crazyyao0.
// Modified by https://github.com/botany233 on 2026.2
#pragma once
#include <array>
#include <memory>
#include <future>
#include <mutex>
#include <unordered_map>
#include <algorithm>
#include "data_struct.hpp"
#include "defines.hpp"
#include <cstdint>
#include <vector>
#include <span>
#ifdef __AVX2__
#include <immintrin.h>
#endif

#include "LDB.hpp"
#include "src/util.hpp"
#include "src/quaternion.hpp"
#include "src/Vector3.hpp"
#include "src/VectorLF3.hpp"
#include "src/DotNet35Random.hpp"
#include "const_value.hpp"

#pragma warning(disable:4267)
#pragma warning(disable:4244)
#pragma warning(disable:4838)

enum class EPlanetState : uint8_t {
	None = 0, // 未生成
	Theme = 1 << 0, // 行星主题
	UpperVeinPoint = 1 << 1, // 矿点上限
	UpperVeinAmounts = 1 << 2, // 矿量上限
	RealVein = 1 << 3, // 真实矿物
};

enum class EStarState : uint8_t {
	None = 0, // 未生成
	Initialized = 1 << 0, // 已初始化
	DarkFogNest = 1 << 1, // 黑雾巢穴
	DarkFogBase = 1 << 2, // 黑雾基地
	Planets = 1 << 3, // 行星
};

constexpr EPlanetState operator|(EPlanetState left,EPlanetState right) {
	return static_cast<EPlanetState>(static_cast<uint8_t>(left) | static_cast<uint8_t>(right));
}
constexpr EPlanetState& operator|=(EPlanetState& left,EPlanetState right) {
	return left = left | right;
}
constexpr bool operator&(EPlanetState left,EPlanetState right) {
	return (static_cast<uint8_t>(left) & static_cast<uint8_t>(right)) != 0;
}
constexpr EStarState operator|(EStarState left,EStarState right) {
	return static_cast<EStarState>(static_cast<uint8_t>(left) | static_cast<uint8_t>(right));
}
constexpr EStarState& operator|=(EStarState& left,EStarState right) {
	return left = left | right;
}
constexpr bool operator&(EStarState left,EStarState right) {
	return (static_cast<uint8_t>(left) & static_cast<uint8_t>(right)) != 0;
}

class StarClassSimple;
class GalaxyClassSimple;

// 行星直接持有基础信息和一组资源，通过状态位标记资源的生成情况。
class PlanetClassSimple
{
public:
	int seed;
	int info_seed;
	int id;
	int index;
	int orbitAround;
	int number;
	int orbitIndex;
	float maxorbitRadius;
	int base_num;
	uint8_t waterItemId;
	uint8_t singularity;
	uint8_t dsp_level;
	EPlanetState state;
	uint32_t type_mask;

	int theme;
	float temperatureBias;
	int algoId;
	float orbitRadius;
	double mod_x;
	double mod_y;
	PlanetClassSimple* orbitAroundPlanet = nullptr;
	std::span<PlanetClassSimple> moons;
	StarClassSimple* star;
	uint8_t type_id;
	EPlanetType type;

	uint16_t vein_mask;
	std::array<uint16_t,14> veins_point{};
	std::array<uint64_t,14> veins_amount{};
	std::array<float,14> veins_amount_percent;

	PlanetClassSimple() {}
	void init(StarClassSimple& parent,int index,int orbitAround,int orbitIndex,int number,bool gasGiant,int info_seed,int gen_seed);
	bool ensure_theme();
	bool ensure_upper_veins(bool amount);
	bool ensure_real_veins();
private:
	void generate_theme();
	void generate_upper_points();
	void generate_upper_amount();
};

// 恒星管理自身行星范围，通过 galaxy 保证跨恒星的生成顺序。
class StarClassSimple
{
public:
	int planet_num;
	int seed;
	int index;
	int id;
	int planet_num_seed;
	int nest_num;
	int base_num;
	int darkfog_seed;
	int maxHiveCount;
	uint32_t type_mask;
	VectorLF3 position; //单位：LY
	VectorLF3 uPosition; //单位：m
	float resourceCoef;
	float color;
	float safetyFactor;
	float mass;
	float age;
	EStarType type; // ensure_star 前为需求值，之后为实际值
	ESpectrType spectr; // ensure_star 前为需求值，之后为实际值
	uint8_t type_id;
	EStarState state;
	float luminosity;
	float radius;
	float habitableRadius;
	float dysonRadius;
	float orbitScaler;
	float distance;
	std::span<PlanetClassSimple> planets;

	GalaxyClassSimple* galaxy;
	uint16_t vein_mask;
	std::array<uint16_t,14> upper_veins_point;
	std::array<uint64_t,14> upper_veins_amount;
	std::array<uint16_t,14> real_veins_point;
	std::array<uint64_t,14> real_veins_amount;

	StarClassSimple() {}
	void init(GalaxyClassSimple& parent,int star_index,int star_seed,EStarType requested_type,ESpectrType requested_spectr);
	void ensure_star(); // 将候选类型掩码收窄为实际类型
	void ensure_planet_count();
	void ensure_planets(); //初始化star的所有planet
	void ensure_themes(); //设置star的所有planet主题
	void ensure_nest();
	void ensure_bases();
	void set_vein_mask();
private:
	void init_birth(int seed);
	void init_planets();
	void SetStarAge(double rn,double rt);
};

struct StarPositionData {
	int seed_id = 0;
	std::uint8_t valid_position_num = 0;
	std::array<VectorLF3,64> positions{};
};
class StarPositionCache {
public:
	// 输入合法性由调用方保证：1 <= need_position <= 64；非零时 need_position <= max_position <= 64。
	static std::shared_ptr<const StarPositionData> get(int seed_id,std::uint8_t need_position,std::uint8_t max_position);
private:
	struct PositionFlight {
		std::promise<std::shared_ptr<const StarPositionData>> promise;
		std::shared_future<std::shared_ptr<const StarPositionData>> future = promise.get_future().share();
	};
	static std::mutex mutex;
	static std::array<std::shared_ptr<const StarPositionData>,128> cache;
	static std::unordered_map<int,std::shared_ptr<PositionFlight>> inflight;
};

// 搜索用轻量星系生成器，按检查阶段生成所需数据。
class GalaxyClassSimple
{
public:
	bool is_combat_mode;
	float initial_colonize;
	float max_density;
	float initial_growth;
	float growth_speed_factor;
	std::uint8_t max_position = 0; // 0 禁用；否则必须覆盖当前星数且不超过 64，init 保留此设置。
	bool is_rare_resource;
	bool is_infinite_resource;
	bool is_gen_position;
	int generated_planets;
	int seed;
	int starCount;
	int planet_count;
	float resource_multiplier;
	int habitableCount;
	int birthPlanetId;
	int generated_stars;
	// 汇总所有已生成资源；上界未必覆盖所有行星，由调用方按需求补齐。
	std::array<uint64_t,14> upper_veins_point;
	std::array<uint64_t,14> upper_veins_amount;
	std::array<uint64_t,14> real_veins_point;
	std::array<uint64_t,14> real_veins_amount;
	std::vector<StarClassSimple> stars;
	std::vector<PlanetClassSimple> planets;

	GalaxyClassSimple() {}
	GalaxyClassSimple(const GalaxyClassSimple&) = delete;
	GalaxyClassSimple& operator=(const GalaxyClassSimple&) = delete;
	void init(const SeedStruct& input);
	void ensure_star_position();
	void ensure_planet_count();
};
