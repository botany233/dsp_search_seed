// Original 2022 Copyright https://github.com/crazyyao0.
// Modified by https://github.com/botany233 on 2025.10
#pragma once
#include <vector>
#include <string>
#include <cstdint>
#include <string_view>
#include <stdexcept>

#include "src/Maths.hpp"
#include "src/Vector2.hpp"
#include "src/Vector3.hpp"
#include "src/DotNet35Random.hpp"
#include "src/quaternion.hpp"

enum ESpectrType : uint8_t {
    M = 0,
    K = 1,
    G = 2,
    F = 3,
    A = 4,
    B = 5,
    O = 6,
    X = 7
};
enum EStarType : uint8_t {
    MainSeqStar = 0,
    GiantStar = 1,
    WhiteDwarf = 2,
    NeutronStar = 3,
    BlackHole = 4
};
enum EVeinType : uint8_t {
	None_vein = 0,
	Iron = 1,
	Copper = 2,
	Silicium = 3,
	Titanium = 4,
	Stone = 5,
	Coal = 6,
	Oil = 7,
	Fireice = 8,
	Diamond = 9,
	Fractal = 10,
	Crysrub = 11,
	Grat = 12,
	Bamboo = 13,
	Mag = 14,
	Max = 15
};
enum EPlanetSingularity : uint8_t {
    None = 0,
    TidalLocked = 1,
    TidalLocked2 = 2,
    TidalLocked4 = 4,
    LaySide = 8,
    ClockwiseRotate = 0x10,
    MultipleSatellites = 0x20,
	Satellite = 0x40
};

enum class EPlanetType : uint8_t {
    None = 0,
    Vocano = 1,
    Ocean = 2,
    Desert = 3,
    Ice = 4,
    Gas = 5
};

enum class EThemeDistribute : uint8_t {
    Default = 0,
    Birth = 1,
    Interstellar = 2,
    Rare = 3
};

const float orbitRadius[17] = {
  0.0f,
  0.4f,
  0.7f,
  1.0f,
  1.4f,
  1.9f,
  2.5f,
  3.3f,
  4.3f,
  5.5f,
  6.9f,
  8.4f,
  10.0f,
  11.7f,
  13.5f,
  15.4f,
  17.5f
};
const uint16_t planet_veins_mask[] = {
	0x0473,
	0x0000,
	0x0000,
	0x0000,
	0x0000,
	0x013B,
	0x02BF,
	0x1477,
	0x0B3F,
	0x0ABF,
	0x199F,
	0x0B37,
	0x003F,
	0x1573,
	0x147F,
	0x1060,
	0x093F,
	0x1477,
	0x0B3F,
	0x09BF,
	0x0000,
	0x147F,
	0x0C2B,
	0x09BF,
	0x167F
};
const uint16_t star_veins_mask[] = {
	0x0000,
	0x0000,
	0x0000,
	0x0000,
	0x0000,
	0x0000,
	0x0000,
	0x0000,
	0x0000,
	0x0000,
	0x0000,
	0x0000,
	0x0000,
	0x0000,
	0x0B00, //白矮星，类型编号 14
	0x2000, //中子星，类型编号 15
	0x2000, //黑洞，类型编号 16
	0x0000
};
const float resource_rates[] = {
	0.1f,0.3f,0.5f,0.8f,1.0f,1.5f,2.0f,3.0f,5.0f,8.0f,100.0f
};
// 按游戏黑雾设置滑块的顺序排列，从零开始索引。
constexpr float dark_fog_initial_colonize_rates[] = {
	0.01f,0.25f,0.5f,0.75f,1.0f,1.5f,2.0f
};
constexpr float dark_fog_max_density_rates[] = {
	1.0f,1.5f,2.0f,2.5f,3.0f
};
constexpr float dark_fog_initial_growth_rates[] = {
	0.0f,0.25f,0.5f,0.75f,1.0f,1.5f,2.0f
};
constexpr float dark_fog_growth_speed_factors[] = {
	0.25f,0.5f,1.0f,2.0f,3.0f
};

class Pose {
public:
	Vector3 position;
	Quaternion rotation;
	// 构造函数
	Pose() {
		position = Vector3();
		rotation = Quaternion();
	};

	Pose(Vector3 position,Quaternion rotation) {
		this->position = position;
		this->rotation = rotation;
	};
};

class PlanetClass
{
public:
	int seed;
	int infoSeed;
	int id;
	int index;
	int orbitAround;
	int number;
	int orbitIndex;
	std::string name_enus;
	std::string name_zhcn;
	std::string overrideName;
	float orbitRadius = 1.0f;
	float maxorbitRadius;
	float orbitInclination;
	float orbitLongitude;
	double orbitalPeriod = 3600.0;
	float orbitPhase;
	float obliquity; //倾角
	double rotationPeriod = 480.0;
	float rotationPhase;
	float radius = 200.0f;
	float scale = 1.0f;
	float sunDistance;
	float habitableBias;
	float temperatureBias;
	float ionHeight;
	float windStrength;
	float luminosity;
	float landPercent;
	double mod_x;
	double mod_y;
	float waterHeight;
	int waterItemId;
	bool levelized;
	int iceFlag;
	EPlanetType type;
	uint8_t singularity;
	int theme;
	int algoId;
	int style;
	PlanetClass* orbitAroundPlanet = NULL;
	std::vector<int> gasItems;
	std::vector<float> gasSpeeds;
	std::string display_name;
	Quaternion runtimeOrbitRotation;
	Quaternion runtimeSystemRotation;
	Vector3 birthPoint;
	Vector3 birthResourcePoint0;
	Vector3 birthResourcePoint1;
	int veins_point[14];
	uint64_t veins_amount[14];
	int type_id;
	int base_num = 0;

	inline float realRadius() const {
		return radius * scale;
	}

	inline float get_ion_enhance() const {
		float real_radius = realRadius();
		float temp = real_radius + ionHeight * 0.6f;
		return sqrt(temp*temp-real_radius*real_radius)/temp;
	}

	std::vector<std::string> GetPlanetSingularityVector() const {
		std::vector<std::string> singularityVector;
		if((singularity & EPlanetSingularity::TidalLocked) != EPlanetSingularity::None)
			singularityVector.push_back("潮汐锁定永昼永夜");
		if((singularity & EPlanetSingularity::TidalLocked2) != EPlanetSingularity::None)
			singularityVector.push_back("轨道共振1:2");
		if((singularity & EPlanetSingularity::TidalLocked4) != EPlanetSingularity::None)
			singularityVector.push_back("轨道共振1:4");
		if((singularity & EPlanetSingularity::LaySide) != EPlanetSingularity::None)
			singularityVector.push_back("横躺自转");
		if((singularity & EPlanetSingularity::ClockwiseRotate) != EPlanetSingularity::None)
			singularityVector.push_back("反向自转");
		if((singularity & EPlanetSingularity::MultipleSatellites) != EPlanetSingularity::None)
			singularityVector.push_back("多卫星");
		if((singularity & EPlanetSingularity::Satellite) != EPlanetSingularity::None)
			singularityVector.push_back("卫星");
		return singularityVector;
	}
};

class StarClass {
public:
	static constexpr std::string_view type_names[18] = {
		"M型恒星","K型恒星","G型恒星","F型恒星","A型恒星","B型恒星","O型恒星",
		"M型红巨星","K型红巨星","G型黄巨星","F型黄巨星","A型白巨星","B型蓝巨星","O型蓝巨星",
		"白矮星","中子星","黑洞","未知恒星类型"
	};

	int seed;
	int index;
	int id;
	std::string name_enus;
	std::string name_zhcn;
	std::string overrideName;
	VectorLF3 position;
	VectorLF3 uPosition;
	float mass = 1.0f;
	float lifetime = 50.0f;
	float age;
	EStarType type;
	float temperature = 8500.0f;
	ESpectrType spectr;
	float classFactor;
	float color;
	float luminosity = 1.0f;
	float radius = 1.0f;
	float acdiskRadius;
	float habitableRadius = 1.0f;
	float lightBalanceRadius = 1.0f;
	float dysonRadius = 10.0f;
	float orbitScaler = 1.0f;
	float asterBelt1OrbitIndex;
	float asterBelt2OrbitIndex;
	float asterBelt1Radius;
	float asterBelt2Radius;
	int planetCount;
	float level;
	float resourceCoef = 1.0f;
	int nest_num = 0;
	int maxHiveCount = 0;
	float safetyFactor = 0.0f;

	std::vector<PlanetClass> planets;

	float physicsRadius() const {
		return radius * 1200;
	}

	float dysonLumino() const {
		return Mathf.Round((float)Math.Pow(luminosity,0.33000001311302185) * 1000.0f) / 1000.0f;
	}

	std::string typeString() const {
		return std::string(type_names[typeId()]);
	}

	int typeId() const {
		switch(type) {
			case EStarType::MainSeqStar:
				return spectr != ESpectrType::X ? static_cast<uint8_t>(spectr) : 17;
			case EStarType::GiantStar:
				if(spectr != ESpectrType::X)
					return static_cast<uint8_t>(spectr) + 7;
				throw std::runtime_error("Unknown star type");
			case EStarType::WhiteDwarf:
				return 14;
			case EStarType::NeutronStar:
				return 15;
			case EStarType::BlackHole:
				return 16;
			default:
				return 17;
		}
	}
};
