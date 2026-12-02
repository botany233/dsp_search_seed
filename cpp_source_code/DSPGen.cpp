#include "DSPGen.hpp"
#include "src/RandomTable.hpp"
#include <format>
#include <ostream>

static std::string FogBits(float value) {
	return std::format("{:08X}",std::bit_cast<std::uint32_t>(value));
}

static std::string FogBits(double value) {
	return std::format("{:016X}",std::bit_cast<std::uint64_t>(value));
}

static void WriteFogVector(std::ostream& trace,const Vector3& value) {
	trace << '\t' << FogBits(value.x) << '\t' << FogBits(value.y) << '\t' << FogBits(value.z) << '\n';
}

// StarGen.cs 的普通恒星安全系数。
static float InitialHiveSafety(const StarClass& star,double roll) {
	float danger = Mathf.Pow(star.color,1.3f);
	float distance = static_cast<float>(star.position.magnitude());
	distance = Mathf.Clamp(static_cast<float>((static_cast<double>(distance) - 2.0) / 20.0),0.0f,2.5f);
	if(distance > 1.0f) {
		distance = Mathf.Log(distance) + 1.0f;
		distance = Mathf.Log(distance) + 1.0f;
	}
	distance /= 1.4f;
	switch(star.type) {
	case EStarType::BlackHole:
		danger = 5.0f;
		break;
	case EStarType::NeutronStar:
		danger = 1.7f;
		break;
	case EStarType::WhiteDwarf:
		danger = 1.2f;
		break;
	case EStarType::GiantStar:
		danger = Mathf.Max(0.6f,danger);
		break;
	default:
		if(star.spectr == ESpectrType::O)
			danger += 0.05f;
		break;
	}
	danger *= 0.9f;
	danger += 0.07f;
	return Mathf.Clamp01(static_cast<float>(1.0 - static_cast<double>(Mathf.Pow(danger,0.73f)) * Mathf.Pow(distance,0.27f)
		+ static_cast<double>(static_cast<float>(roll)) * 0.08f - 0.04f));
}

void GalaxyClass::CreateInitialHives(StarClass& star,int random_seed,bool is_birth_star) {
	DotNet35Random random(random_seed);
	const double safety_roll = random.NextDouble();
	star.safetyFactor = is_birth_star
		? static_cast<float>(static_cast<double>(0.847f) + static_cast<double>(static_cast<float>(safety_roll)) * 0.026f)
		: InitialHiveSafety(star,safety_roll);

	const int density_roll = random.Next(0,1000);
	const bool epic_hive = star.type == EStarType::BlackHole || star.type == EStarType::NeutronStar;
	const int max_hive_count = static_cast<int>(static_cast<double>(max_density) * (epic_hive ? 2 : 1) * 1000.0
		+ density_roll + 0.5) / 1000;
	star.maxHiveCount = max_hive_count;
	int count = 0;
	if(initial_colonize >= 0.015f) {
		float average;
		float deviation = 0.5f;
		int min_count = 0;
		if(is_birth_star) {
			min_count = static_cast<double>(initial_colonize) * max_hive_count < 0.7f ? 0 : 1;
			average = static_cast<float>(static_cast<double>(0.6f) * initial_colonize * max_hive_count);
			if(average < 1.0f)
				deviation = static_cast<float>(static_cast<double>(Mathf.Sqrt(average)) * 0.29f + 0.21f);
			else
				average = Mathf.Min(average,static_cast<float>(max_hive_count));
		} else {
			const float safety = Mathf.Pow(Mathf.Clamp01(static_cast<float>(static_cast<double>(star.safetyFactor) * 1.05f - 0.15f)),0.82f);
			float colonize = static_cast<float>(static_cast<double>(Mathf.Clamp01(static_cast<float>(
				1.0 - safety - static_cast<double>(max_hive_count - 1) * 0.05f)))
				* (static_cast<double>(1.1f) - static_cast<double>(max_hive_count) * 0.1f));
			if(initial_colonize <= 1.0f) {
				colonize *= initial_colonize;
			} else {
				const double extra = static_cast<double>(initial_colonize) - 1.0;
				colonize = Mathf.Lerp(colonize,static_cast<float>(1.0 + extra * 0.2f),static_cast<float>(extra * 0.5));
			}
			switch(star.type) {
			case EStarType::GiantStar:
				colonize *= 1.2f;
				break;
			case EStarType::WhiteDwarf:
				colonize *= 1.4f;
				break;
			case EStarType::NeutronStar:
				colonize *= 1.6f;
				break;
			case EStarType::BlackHole:
				colonize *= 1.8f;
				break;
			default:
				if(star.spectr == ESpectrType::O)
					colonize *= 1.1f;
				break;
			}
			average = Mathf.Min(colonize * max_hive_count,max_hive_count + 0.75f);
			if(static_cast<double>(average) <= 0.01)
				deviation = 0.0f;
			else if(average < 1.0f)
				deviation = static_cast<float>(static_cast<double>(Mathf.Sqrt(average)) * 0.29f + 0.21f);
			else if(average > 1.0f)
				deviation = static_cast<float>(0.3f + static_cast<double>(0.2f) * average);
		}
		count = SampleInitialHiveCount([&] {
			const double r1 = random.NextDouble();
			const double r2 = random.NextDouble();
			const float sample = RandNormal(average,deviation,r1,r2);
			if(initial_fog_trace)
				*initial_fog_trace << "N\t" << FogBits(average) << '\t' << FogBits(deviation) << '\t'
					<< FogBits(r1) << '\t' << FogBits(r2) << '\t' << FogBits(sample) << '\n';
			return sample;
		},min_count,max_hive_count,is_birth_star);
	}
	if(star.type == EStarType::BlackHole) {
		const int minimum = static_cast<int>(static_cast<double>(max_density) * 1000.0 + density_roll + 0.5) / 1000;
		count = std::max(count,std::max(1,minimum));
	}
	// SpaceSector.SetForNewGame 只在前 100 颗恒星创建初始巢穴。
	star.nest_num = star.index < 100 ? count : 0;
}

int GalaxyClass::InitialGrowthToTicks(int growth_ticks,double build_speed) {
	double growth_speed = std::max(build_speed,0.01);
	if(growth_speed < 1.0)
		growth_speed = Math.Pow(growth_speed,0.7);
	const double early_speed = std::max(growth_speed,1.0);
	const double early_ticks = growth_ticks / early_speed;
	if(early_ticks < 3600.0)
		return static_cast<int>(early_ticks + 0.9999);
	growth_ticks -= static_cast<int>(3600.0 * early_speed + 0.9999);
	return static_cast<int>(growth_ticks / growth_speed + 3600.9999);
}

int GalaxyClass::TicksToBuildChances(int ticks,double build_speed) {
	const double early_speed = std::max(build_speed,1.0);
	if(ticks < 3600)
		return static_cast<int>(ticks * early_speed + 0.9999);
	return static_cast<int>(3600.0 * early_speed + (ticks - 3600) * build_speed + 0.9999);
}

float GalaxyClass::VirtualHiveMatterDemand(int chances) {
	// EnemyDFConfigs.cs 中的 VirtualHiveMatterDamandByTime。
	static constexpr float demand[] = {
		0.0f, 15.5f, 29.0f, 43.6f, 58.1f, 72.6f, 87.1f, 101.7f, 116.2f, 130.7f,
		145.2f, 159.7f, 174.3f, 189.7f, 164.4f, 189.0f, 246.7f, 275.8f, 198.4f, 160.8f,
		170.6f, 169.4f, 134.1f, 121.1f, 143.6f, 135.0f, 167.6f, 139.3f, 126.0f, 108.4f,
		97.0f, 98.6f, 105.6f, 108.5f, 114.8f, 119.3f, 116.7f, 115.6f, 121.4f, 121.4f,
		124.2f, 125.5f, 127.7f, 123.7f, 125.4f, 118.0f, 109.1f, 119.1f, 116.0f, 111.9f,
		110.3f, 122.4f, 142.9f, 154.1f, 147.8f, 140.0f, 134.7f, 124.2f, 121.7f, 130.1f,
		142.2f, 157.7f, 170.8f, 171.1f, 178.2f, 202.6f, 225.2f, 248.8f, 264.5f, 234.2f,
		210.9f, 214.5f, 250.4f, 261.6f, 239.7f, 243.2f, 231.7f, 230.8f, 224.0f, 238.2f,
		263.7f, 247.4f, 257.7f, 258.2f, 247.3f, 228.2f, 236.2f, 243.8f, 239.7f, 234.4f,
		239.7f, 239.0f, 236.3f, 232.1f, 234.2f, 233.1f, 229.0f, 220.8f, 210.9f, 221.1f,
		223.5f, 220.0f, 221.2f, 234.1f, 239.7f, 245.3f, 239.4f, 253.1f, 253.3f, 251.2f,
		264.4f, 287.6f, 285.2f, 305.7f, 318.5f, 308.4f, 307.0f, 297.3f, 284.4f, 281.5f,
		271.2f, 259.7f, 254.6f, 243.4f, 239.9f, 236.3f, 232.7f, 233.4f, 236.2f, 241.9f,
		244.0f, 245.8f, 251.8f, 258.5f, 257.2f, 251.2f, 243.7f, 238.7f, 232.8f, 228.5f,
		226.1f, 224.7f, 224.5f, 224.4f, 224.3f, 222.4f, 222.4f, 228.1f, 233.8f, 238.0f,
		238.9f, 247.2f, 266.0f, 289.0f, 297.0f, 290.0f, 283.4f, 273.0f, 271.9f, 296.3f,
		288.7f, 287.5f, 288.1f, 287.6f, 286.3f, 288.7f, 290.2f, 289.1f, 287.8f, 288.7f,
		288.3f, 287.7f, 294.3f, 295.7f, 293.0f, 296.9f, 300.9f, 298.0f, 295.3f, 298.7f,
		301.1f, 299.9f, 290.8f, 286.6f, 292.3f, 306.0f, 305.0f, 302.8f, 305.4f, 302.8f,
		306.2f, 326.5f, 325.4f, 326.7f, 326.7f, 327.0f, 327.0f, 328.0f, 327.5f, 326.8f,
		327.1f, 325.7f, 324.9f, 325.1f, 323.3f, 323.3f, 321.6f, 322.1f, 320.7f, 320.3f,
		318.7f, 318.2f, 319.7f, 319.2f, 319.0f, 319.2f, 320.0f, 327.7f, 343.8f, 342.4f,
		343.5f, 344.0f, 342.3f, 343.9f, 344.2f, 342.3f, 345.1f, 344.2f, 342.9f, 342.6f,
		343.1f, 343.4f, 342.6f, 343.2f, 344.2f, 343.0f, 344.4f, 344.9f, 343.8f, 348.9f,
		369.2f, 369.2f, 369.2f, 368.3f, 367.6f, 368.0f, 369.0f, 368.2f, 368.5f, 367.6f,
		368.8f, 369.0f, 368.9f, 368.6f, 369.3f, 368.0f, 368.3f, 369.2f, 367.1f, 367.5f,
		368.6f, 367.9f, 368.6f, 367.6f, 368.5f, 367.7f, 369.3f, 368.1f, 368.7f, 367.6f,
		368.1f, 368.2f, 368.1f, 368.9f, 368.8f, 369.4f, 368.8f, 368.6f, 368.8f, 371.4f,
		394.6f, 394.2f, 393.6f, 393.8f, 394.0f, 394.3f, 394.2f, 394.1f, 393.9f, 394.2f,
		393.7f, 394.2f, 394.4f, 393.5f, 394.1f, 393.5f, 393.3f, 394.0f, 393.7f, 394.4f,
		393.7f, 394.0f, 394.2f, 393.6f, 394.1f, 394.0f, 394.0f, 394.1f, 394.5f, 393.8f,
		393.8f, 394.5f, 393.9f, 393.6f, 393.5f, 393.9f, 394.4f, 394.2f, 393.9f, 393.8f,
		394.3f, 393.6f, 393.5f, 393.5f, 393.5f, 394.0f, 394.3f, 394.1f, 394.5f, 394.5f,
		394.3f, 393.3f, 394.0f, 394.0f, 394.1f, 394.2f, 393.9f, 394.3f, 393.9f, 394.2f,
		393.6f, 394.0f, 394.6f, 394.1f, 393.6f, 394.4f, 394.0f, 408.1f, 420.3f, 420.3f,
		420.3f, 420.3f, 420.3f, 420.3f, 420.3f, 420.3f, 420.3f, 420.3f, 420.3f, 420.3f,
		420.3f
	};
	return demand[std::clamp(chances / 600,0,static_cast<int>(std::size(demand)) - 1)];
}

int GalaxyClass::InitialHiveSeed(int star_seed,int hive_index) {
	std::uint32_t seed = static_cast<std::uint32_t>(star_seed) * 305419896u + static_cast<std::uint32_t>(hive_index);
	if(seed == 0x80000000u)
		seed = 0;
	if(seed > 0x80000000u)
		seed = 0u - seed;
	return static_cast<int>(seed & 0x0FFFFFFFu);
}

Vector3 GalaxyClass::InitialRelayBias(const StarClass& star,const PlanetClass& planet,bool is_birth_planet) {
	DotNet35Random random(planet.seed);
	for(int i = 0; i < 4; ++i)
		random.Next();
	const int birth_seed = random.Next();
	if(is_birth_planet) {
		Vector3 birth_point = GenerateBirthPoint(star,planet,birth_seed);
		birth_point.Normalize();
		return (birth_point * 0.75f) * 2.0f;
	}

	DotNet35Random bias_random(random.Next());
	const float x = static_cast<float>(static_cast<double>(static_cast<float>(bias_random.NextDouble())) * 2.0 - 1.0);
	const float y = static_cast<float>(bias_random.NextDouble()) - 0.5f;
	const float z = static_cast<float>(static_cast<double>(static_cast<float>(bias_random.NextDouble())) * 2.0 - 1.0);
	Vector3 bias(x,y,z);
	bias.Normalize();
	bias *= static_cast<float>(bias_random.NextDouble() * 0.4 + 0.2);
	return bias * 0.97f;
}

double GalaxyClass::InitialRelayDistanceSquared(const Vector3& landing,double x,double y,double z) {
	const Vector3 delta(static_cast<float>(landing.x - x),static_cast<float>(landing.y - y),static_cast<float>(landing.z - z));
	return static_cast<double>(delta.x) * delta.x + static_cast<double>(delta.y) * delta.y
		+ static_cast<double>(delta.z) * delta.z;
}

bool GalaxyClass::PlaceInitialRelay(SystemRandom& random,const Vector3& bias,float radius,std::vector<Vector3>& landings,
	std::ostream* trace,int star_index,int hive_index,int planet_id) {
	// 基地初始成长和朝向各消耗一次随机值。
	random.NextDouble();
	random.NextDouble();
	for(int attempt = 0; attempt < 80; ++attempt) {
		double x,y,z,length_squared;
		do {
			x = random.NextDouble() * 2.0 - 1.0;
			y = random.NextDouble() * 2.0 - 1.0;
			z = random.NextDouble() * 2.0 - 1.0;
			length_squared = x * x + y * y + z * z;
		} while(length_squared == 0.0 || length_squared > 1.0);
		x -= bias.x;
		y -= bias.y;
		z -= bias.z;
		const double scale = radius / Math.Sqrt(x * x + y * y + z * z);
		x *= scale;
		y *= scale;
		z *= scale;
		bool occupied = false;
		for(const Vector3& landing : landings) {
			const double distance_squared = InitialRelayDistanceSquared(landing,x,y,z);
			if(trace)
				*trace << "D\t" << FogBits(distance_squared) << '\n';
			if(distance_squared < 11664.0f) {
				occupied = true;
				break;
			}
		}
		if(trace)
			*trace << "C\t" << star_index << '\t' << hive_index << '\t' << planet_id << '\t'
				<< FogBits(x) << '\t' << FogBits(y) << '\t' << FogBits(z) << '\t' << occupied << '\n';
		if(!occupied) {
			landings.emplace_back(static_cast<float>(x),static_cast<float>(y),static_cast<float>(z));
			if(trace) {
				*trace << "L\t" << star_index << '\t' << hive_index << '\t' << planet_id;
				WriteFogVector(*trace,landings.back());
			}
			random.Next(250001); // 中继站建造器能量。
			return true;
		}
	}
	return false;
}

void GalaxyClass::CreatePlanetLayout() {
	birthPlanetId = 0;
	habitableCount = 0;
	for(StarClass& star : stars) {
		star.planets.clear();
		CreateStarPlanets(star);
	}
	if(!stars.empty()) {
		for(const PlanetClass& planet : stars.front().planets) {
			if(LDB.Select(planet.theme).Distribute == EThemeDistribute::Birth) {
				birthPlanetId = planet.id;
				break;
			}
		}
	}
}

void GalaxyClass::CreateInitialRelays(StarClass& star) {
	for(PlanetClass& planet : star.planets)
		planet.base_num = 0;
	if(!is_combat_mode || star.nest_num == 0)
		return;

	const double build_speed = static_cast<double>(growth_speed_factor) / 2.0;
	struct RelayLandings {
		std::vector<Vector3> positions;
		Vector3 bias;
		bool bias_ready = false;
	};
	std::vector<RelayLandings> landings(star.planets.size());
	int hive_adjustment = 2 - star.nest_num;
	hive_adjustment = std::max(hive_adjustment >= 0 ? hive_adjustment * 2 : (hive_adjustment - 2) / 2,-3);
	const int planet_limit = std::max(star.maxHiveCount > 5 ? 12 - star.maxHiveCount : 7,1);
	const double danger = 1.0 - star.safetyFactor;
	const float growth = Mathf.Pow(static_cast<float>(danger),1.4f);
	const float relay_factor = static_cast<float>((danger * 0.6f + 0.8f)
		* (1.0 + 0.125f * (static_cast<double>(max_density) - 1.0)));
	for(int hive_index = 0; hive_index < star.nest_num; ++hive_index) {
		const int hive_seed = InitialHiveSeed(star.seed,hive_index);
		int table_seed = hive_seed & 0xFFFF;
		int ticks = 600 + static_cast<int>(static_cast<double>(growth) * 72000.0) + RandomTable::Integer(table_seed,600);
		ticks = static_cast<int>(static_cast<double>(ticks) * initial_growth);
		ticks = std::max(4,InitialGrowthToTicks(ticks,build_speed));
		const int chances = TicksToBuildChances(ticks,build_speed);
		const float matter = VirtualHiveMatterDemand(chances);
		if(initial_fog_trace)
			*initial_fog_trace << "H\t" << star.index << '\t' << hive_index << '\t' << hive_seed << '\t'
				<< table_seed << '\t' << ticks << '\t' << chances << '\t' << FogBits(matter) << '\n';
		const float relay_demand = static_cast<float>((static_cast<double>(matter) + 20.0) / 60.0 * relay_factor);
		const int ceiling = Mathf.CeilToInt(relay_demand);
		if(initial_fog_trace)
			*initial_fog_trace << "Q\t" << FogBits(relay_demand) << '\t' << ceiling << '\n';
		int quota = ceiling + ticks / 54000 + hive_adjustment;
		const int relay_limit = (ticks - 300) / 600;
		quota = std::min(quota,relay_limit);

		SystemRandom random(hive_seed);
		for(int i = 0; i < star.planetCount; ++i) {
			PlanetClass& planet = star.planets[i];
			if(planet.type == EPlanetType::Gas)
				continue;
			const bool is_birth_planet = planet.id == birthPlanetId;
			const bool is_last_planet = i == star.planetCount - 1;
			const int count = std::min({is_birth_planet ? 1 : (is_last_planet ? quota : (quota + 1) / 2),planet_limit,relay_limit});
			quota -= count;
			if(count <= 0)
				continue;

			RelayLandings& landing = landings[i];
			if(!landing.bias_ready) {
				landing.bias = InitialRelayBias(star,planet,is_birth_planet);
				landing.bias_ready = true;
				if(initial_fog_trace) {
					*initial_fog_trace << "B\t" << planet.id;
					WriteFogVector(*initial_fog_trace,landing.bias);
				}
			}
			for(int j = 0; j < count; ++j) {
				if(PlaceInitialRelay(random,landing.bias,planet.realRadius() + 70.0f,landing.positions,
					initial_fog_trace,star.index,hive_index,planet.id))
					++planet.base_num;
			}
		}
	}
}

void GalaxyClass::CreatePlanets() {
	CreatePlanetLayout();
	if(is_combat_mode)
		for(StarClass& star : stars)
			CreateInitialRelays(star);
}
