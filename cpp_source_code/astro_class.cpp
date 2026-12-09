// Original 2022 Copyright https://github.com/crazyyao0.
// Modified by https://github.com/botany233 on 2026.2
#include <bit>
#include <future>
#include <stdexcept>
#include <mutex>
#include <unordered_map>
#include "astro_class.hpp"
#include "PlanetAlgorithm.hpp"
#include "src/RandomTable.hpp"
#include "src/SystemRandom.hpp"

static bool matches_theme_distribution(const ThemeProto& theme,EPlanetType type,bool birth_star) {
	if(birth_star && type == EPlanetType::Ocean)
		return theme.Distribute == EThemeDistribute::Birth;
	return theme.PlanetType == type && (theme.Distribute == EThemeDistribute::Default ||
		(!birth_star && theme.Distribute == EThemeDistribute::Interstellar));
}

static uint32_t possible_planet_type_mask(EPlanetType type,bool birth_star) {
	constexpr std::size_t type_count = static_cast<std::size_t>(EPlanetType::Gas) + 1;
	using TypeMasks = std::array<std::array<uint32_t,type_count>,2>;
	static const TypeMasks masks = [] {
		TypeMasks result{};
		for(int id : LDB.themeIds) {
			const ThemeProto& theme = LDB.Select(id);
			const uint32_t bit = uint32_t{1} << theme.TypeId;
			for(std::size_t i = 0; i < type_count; ++i) {
				for(int birth = 0; birth < 2; ++birth) {
					// 温度和前序主题去重可能耗尽首选候选，此时还会回退到荒漠主题。
					if(theme.PlanetType == EPlanetType::Desert || matches_theme_distribution(theme,static_cast<EPlanetType>(i),birth != 0))
						result[birth][i] |= bit;
				}
			}
		}
		return result;
	}();
	return masks[birth_star][static_cast<std::size_t>(type)];
}

bool PlanetClassSimple::ensure_theme() {
	if(state & EPlanetState::Theme)
		return false;
	// 同一恒星的主题按前序结果排除，先补齐前序行星，再生成自身主题。
	int first = index;
	while(first > 0 && !(star->planets[first - 1].state & EPlanetState::Theme))
		--first;
	for(int i = first; i <= index; ++i)
		star->planets[i].generate_theme();
	return true;
}

void PlanetClassSimple::generate_theme() {
	// 重放行星信息随机序列，保持主题、算法和修正参数的原始随机位置。
	DotNet35Random random(info_seed);
	for(int i=0;i<12;i++) random.NextDouble();
	double rand1 = random.NextDouble();
	random.NextDouble();
	double rand2 = random.NextDouble();
	double rand3 = random.NextDouble();
	double rand4 = random.NextDouble();
	random.Next();
	int tmp_theme[25];
	int tmp_theme_num = 0;

	const std::vector<int>& themeIds = LDB.themeIds;
	int length1 = (int)themeIds.size();
	for(int index1 = 0; index1 < length1; ++index1)
	{
		const ThemeProto& themeProto = LDB.Select(themeIds[index1]);
		bool flag1 = false;
		if(matches_theme_distribution(themeProto,this->type,star->index == 0))
		{
			if(star->index == 0 && this->type == EPlanetType::Ocean)
				flag1 = true;
			else {
				flag1 = ((double)themeProto.Temperature * (double)temperatureBias >= -static_cast<double>(0.1f));
				if(((double)Mathf.Abs(themeProto.Temperature) < 0.5) && themeProto.PlanetType == EPlanetType::Desert)
					flag1 = ((double)Mathf.Abs(temperatureBias) < (double)Mathf.Abs(themeProto.Temperature) + static_cast<double>(0.1f));
			}
		}
		if(flag1)
		{
			for(int index2 = 0; index2 < this->index; ++index2)
			{
				if(star->planets[index2].theme == themeProto.ID)
				{
					flag1 = false;
					break;
				}
			}
		}
		if(flag1)
			tmp_theme[tmp_theme_num++] = themeProto.ID;
	}
	if(!tmp_theme_num)
	{
		for(int index3 = 0; index3 < length1; ++index3)
		{
			const ThemeProto& themeProto = LDB.Select(themeIds[index3]);
			bool flag = false;
			if(themeProto.PlanetType == EPlanetType::Desert)
				flag = true;
			if(flag)
			{
				for(int index4 = 0; index4 < this->index; ++index4)
				{
					if(star->planets[index4].theme == themeProto.ID)
					{
						flag = false;
						break;
					}
				}
			}
			if(flag)
				tmp_theme[tmp_theme_num++] = themeProto.ID;
		}
	}
	if(!tmp_theme_num)
	{
		for(int index = 0; index < length1; ++index)
		{
			const ThemeProto& themeProto = LDB.Select(themeIds[index]);
			if(themeProto.PlanetType == EPlanetType::Desert)
				tmp_theme[tmp_theme_num++] = themeProto.ID;
		}
	}
	this->theme = tmp_theme[(int)(rand1 * (double)tmp_theme_num) % tmp_theme_num];
	const ThemeProto& themeProto1 = LDB.Select(this->theme);
	this->algoId = themeProto1.Algos[(int)(rand2 * (double)themeProto1.Algos.size()) % themeProto1.Algos.size()];
	this->mod_x = (double)themeProto1.ModX.x + rand3 * ((double)themeProto1.ModX.y - (double)themeProto1.ModX.x);
	this->mod_y = (double)themeProto1.ModY.x + rand4 * ((double)themeProto1.ModY.y - (double)themeProto1.ModY.x);

	this->type = themeProto1.PlanetType;
	this->waterItemId = themeProto1.WaterItemId;
	if(themeProto1.Distribute == EThemeDistribute::Birth){
		star->galaxy->birthPlanetId = this->id;
	}
	if(star->dysonRadius > this->maxorbitRadius * 52083.333f)
		this->dsp_level = 2;
	else {
		float temp = NORMAL_PLANET_REAL_RADIUS + themeProto1.IonHeight * 0.6f;
		float ion_enhance = std::sqrt(temp*temp-NORMAL_PLANET_REAL_RADIUS*NORMAL_PLANET_REAL_RADIUS)/temp;
		if((1.041667f-ion_enhance)*this->maxorbitRadius <= 0.00002f * star->dysonRadius)
			this->dsp_level = 1;
		else
			this->dsp_level = 0;
	}
	this->type_id = themeProto1.TypeId;
	this->type_mask = uint32_t{1} << themeProto1.TypeId;
	this->vein_mask = (type == EPlanetType::Gas)? 0 : (planet_veins_mask[themeProto1.ID - 1] | star_veins_mask[star->type_id]);
	if(type == EPlanetType::Gas)
		state |= EPlanetState::RealVein;
	state |= EPlanetState::Theme;
}

void StarClassSimple::ensure_planets() {
	// 宜居数量跨恒星累计，必须按原有恒星顺序推进基础生成。
	while(galaxy->generated_stars <= index)
		galaxy->stars[galaxy->generated_stars].init_planets();
}

static uint16_t get_planet_vein_mask(const PlanetClassSimple& planet) {
	uint16_t vein_mask = 0;
	for(int i = 0; i < 14; ++i)
		if(planet.veins_point[i] > 0)
			vein_mask |= (1 << i);
	return vein_mask;
}

void PlanetClassSimple::generate_upper_points() {
	uint16_t veins_group[14]{};
	float veins_count_percent[14]{};
	// 矿量系数与矿点上界一同生成，供后续矿量计算复用。
	veins_amount_percent.fill(0.0f);

	const ThemeProto& themeProto = LDB.Select(this->theme);
	for(int i = 0; i < themeProto.VeinSpot.size(); i++)
		veins_group[i] = themeProto.VeinSpot[i];
	for(int i = 0; i < themeProto.VeinCount.size(); i++)
		veins_count_percent[i] = themeProto.VeinCount[i];
	for(int i = 0; i < themeProto.VeinOpacity.size(); i++)
		veins_amount_percent[i] = themeProto.VeinOpacity[i];

	const EStarType star_type = star->type;
	if(star_type == EStarType::WhiteDwarf || star_type == EStarType::NeutronStar
		|| star_type == EStarType::BlackHole || !themeProto.RareVeins.empty()) {
		DotNet35Random dotNet35Random1(this->seed);
		dotNet35Random1.Next();
		dotNet35Random1.Next();
		dotNet35Random1.Next();
		dotNet35Random1.Next();
		dotNet35Random1.Next();
		dotNet35Random1.Next();

		float p = 1.0f;
		ESpectrType spectr = this->star->spectr;
		switch(star_type)
		{
		case EStarType::MainSeqStar:
		switch(spectr)
		{
		case ESpectrType::M:
		p = 2.5f;
		break;
		case ESpectrType::K:
		p = 1.0f;
		break;
		case ESpectrType::G:
		p = 0.7f;
		break;
		case ESpectrType::F:
		p = 0.6f;
		break;
		case ESpectrType::A:
		p = 1.0f;
		break;
		case ESpectrType::B:
		p = 0.4f;
		break;
		case ESpectrType::O:
		p = 1.6f;
		break;
		}
		break;
		case EStarType::GiantStar:
		p = 2.5f;
		break;
		case EStarType::WhiteDwarf:
		p = 3.5f;
		++veins_group[8];
		++veins_group[8];
		for(int index = 1; index < 12 && dotNet35Random1.NextDouble() < 0.449999988079071; ++index)
			++veins_group[8];
		veins_count_percent[8] = 0.7f;
		veins_amount_percent[8] = 1.0f;
		++veins_group[9];
		++veins_group[9];
		for(int index = 1; index < 12 && dotNet35Random1.NextDouble() < 0.449999988079071; ++index)
			++veins_group[9];
		veins_count_percent[9] = 0.7f;
		veins_amount_percent[9] = 1.0f;
		++veins_group[11];
		for(int index = 1; index < 12 && dotNet35Random1.NextDouble() < 0.5; ++index)
			++veins_group[11];
		veins_count_percent[11] = 0.7f;
		veins_amount_percent[11] = 0.3f;
		break;
		case EStarType::NeutronStar:
		p = 4.5f;
		++veins_group[13];
		for(int index = 1; index < 12 && dotNet35Random1.NextDouble() < 0.649999976158142; ++index)
			++veins_group[13];
		veins_count_percent[13] = 0.7f;
		veins_amount_percent[13] = 0.3f;
		break;
		case EStarType::BlackHole:
		p = 5.0f;
		++veins_group[13];
		for(int index = 1; index < 12 && dotNet35Random1.NextDouble() < 0.649999976158142; ++index)
			++veins_group[13];
		veins_count_percent[13] = 0.7f;
		veins_amount_percent[13] = 0.3f;
		break;
		}
		for(int index1 = 0; index1 < themeProto.RareVeins.size(); ++index1)
		{
			int rareVein = themeProto.RareVeins[index1];
			float rareSetting1 = this->star->index == 0 ? themeProto.RareSettings[index1 * 4] : themeProto.RareSettings[index1 * 4 + 1];
			float rareSetting2 = themeProto.RareSettings[index1 * 4 + 2];
			float rareSetting3 = themeProto.RareSettings[index1 * 4 + 3];
			rareSetting1 = 1.0f - Mathf.Pow(1.0f - rareSetting1,p);
			rareSetting3 = 1.0f - Mathf.Pow(1.0f - rareSetting3,p);
			if(dotNet35Random1.NextDouble() < (double)rareSetting1)
			{
				++veins_group[rareVein-1];
				veins_count_percent[rareVein-1] = rareSetting3;
				veins_amount_percent[rareVein-1] = rareSetting3;
				for(int index2 = 1; index2 < 12 && dotNet35Random1.NextDouble() < (double)rareSetting2; ++index2)
					++veins_group[rareVein-1];
			}
		}
	}
	for(int i=0;i<14;++i) {
		if(veins_group[i]>1)
			veins_group[i] += 1;
		veins_point[i] = Mathf.RoundToInt(veins_count_percent[i]*24.0f) * veins_group[i];
	}
	veins_point[6] = veins_group[6]; // 石油按油井数量统计。
	// 只有算法 1～6、8～10 使用基类矿脉流程，水下油井候选最多补生 15% 矿组。
	if((algoId >= 1 && algoId <= 6) || (algoId >= 8 && algoId <= 10))
		veins_point[6] += (veins_group[6] * 15 + 99) / 100;
	for(int i=0;i<14;i++) {
		star->upper_veins_point[i] += veins_point[i];
		star->galaxy->upper_veins_point[i] += veins_point[i];
	}
	state |= EPlanetState::UpperVeinPoint;
	vein_mask = get_planet_vein_mask(*this);
}

void PlanetClassSimple::generate_upper_amount() {
	star->galaxy->ensure_star_position();
	bool flag = star->galaxy->birthPlanetId == id;
	float amount_rate_galaxy = star->galaxy->resource_multiplier;
	float num8 = star->resourceCoef;
	if(flag)
		num8 *= 2.0f/3.0f;
	else if(star->galaxy->is_rare_resource)
	{
		if(num8 > 1.0f)
			num8 = Mathf.Pow(num8,0.8f);
		num8 *= 0.7f;
	}
	for(int i=0;i<14;i++)
	{
		if(amount_rate_galaxy >= 100.0f && i!=6) {
			veins_amount[i] = (uint64_t)veins_point[i] * 1000000000;
			continue;
		}
		// 石油使用资源系数的平方根；乘法精度与真实矿脉生成保持一致。
		float amount_coef = i == 6 ? Mathf.Pow(num8,0.5f) : num8;
		veins_amount[i] = Mathf.RoundToInt(static_cast<float>(static_cast<double>(veins_amount_percent[i]) * 100000.0 * static_cast<double>(amount_coef)));
		if(veins_amount[i]<20)
			veins_amount[i] = 20;
		veins_amount[i] += (veins_amount[i]<16000)?Mathf.FloorToInt((float)veins_amount[i]*0.9375f):15000;
		veins_amount[i] = Mathf.RoundToInt((float)veins_amount[i] * 1.1f);
		if(i==6)
		{
			float oil_resource_multiplier;
			if(star->galaxy->is_rare_resource)
				oil_resource_multiplier = 0.5f;
			else
				oil_resource_multiplier = 1.0f;
			veins_amount[i] = Mathf.RoundToInt((float)veins_amount[i] * oil_resource_multiplier);
			if(veins_amount[i]<2500)
				veins_amount[i] = 2500;
		} else
			veins_amount[i] = Mathf.RoundToInt((float)veins_amount[i] * star->galaxy->resource_multiplier);
		if(veins_amount[i]<1)
			veins_amount[i] = 1;
		veins_amount[i] *= veins_point[i];
	}
	for(int i=0;i<14;i++) {
		star->upper_veins_amount[i] += veins_amount[i];
		star->galaxy->upper_veins_amount[i] += veins_amount[i];
	}
	state |= EPlanetState::UpperVeinAmounts;
}

bool PlanetClassSimple::ensure_upper_veins(bool amount) {
	if(state & (EPlanetState::UpperVeinAmounts | EPlanetState::RealVein))
		return false;
	ensure_theme();
	bool is_gen = false;
	if(!(state & EPlanetState::UpperVeinPoint)) {
		generate_upper_points();
		is_gen = true;
	}
	if(amount && !(state & EPlanetState::UpperVeinAmounts)) {
		generate_upper_amount();
		is_gen = true;
	}
	return is_gen;
}

bool PlanetClassSimple::ensure_real_veins() {
	if(state & EPlanetState::RealVein)
		return false;
	// 出生主题影响出生点和矿脉分支，真实资源生成前必须确定出生星球。
	star->galaxy->stars[0].ensure_planets();
	star->galaxy->stars[0].ensure_themes();
	star->galaxy->ensure_star_position();
	uint16_t upper_vein_point[14]{};
	uint64_t upper_vein_amount[14]{};
	std::copy_n(veins_point.begin(),14,upper_vein_point);
	std::copy_n(veins_amount.begin(),14,upper_vein_amount);
	if(type != EPlanetType::Gas) {
		veins_point.fill(0);
		veins_amount.fill(0);
		generate_planet_veins(*this);
	}
	// 恒星与星系汇总只在生成接口中更新，避免调度器重复累计。
	const bool upper_point_before = static_cast<bool>(state & EPlanetState::UpperVeinPoint);
	const bool upper_amount_before = static_cast<bool>(state & EPlanetState::UpperVeinAmounts);
	for(int i=0;i<14;i++) {
		star->real_veins_point[i] += veins_point[i];
		star->real_veins_amount[i] += veins_amount[i];
		star->upper_veins_point[i] -= upper_point_before ? upper_vein_point[i] : 0;
		star->upper_veins_point[i] += veins_point[i];
		star->upper_veins_amount[i] -= upper_amount_before ? upper_vein_amount[i] : 0;
		star->upper_veins_amount[i] += veins_amount[i];
		star->galaxy->real_veins_point[i] += veins_point[i];
		star->galaxy->real_veins_amount[i] += veins_amount[i];
		star->galaxy->upper_veins_point[i] -= upper_point_before ? upper_vein_point[i] : 0;
		star->galaxy->upper_veins_point[i] += veins_point[i];
		star->galaxy->upper_veins_amount[i] -= upper_amount_before ? upper_vein_amount[i] : 0;
		star->galaxy->upper_veins_amount[i] += veins_amount[i];
	}
	state |= EPlanetState::RealVein;
	vein_mask = get_planet_vein_mask(*this);
	star->set_vein_mask();
	return true;
}

void PlanetClassSimple::init(StarClassSimple& parent,int index,int orbitAround,int orbitIndex,int number,bool gasGiant,int info_seed,int gen_seed) {
	PlanetClassSimple& planet = *this;
	StarClassSimple& star = parent;
	planet.singularity = 0;
	planet.waterItemId = planet.dsp_level = 0;
	planet.theme = planet.algoId = 0;
	planet.orbitRadius = 1.0f;
	planet.mod_x = planet.mod_y = 0.0;
	planet.orbitAroundPlanet = nullptr;
	planet.moons = {};
	planet.state = EPlanetState::None;
	planet.base_num = 0;
	planet.veins_point.fill(0);
	planet.veins_amount.fill(0);
	DotNet35Random dotNet35Random(info_seed);
	planet.index = index;
	planet.seed = gen_seed;
	planet.info_seed = info_seed;
	planet.orbitAround = orbitAround;
	planet.orbitIndex = orbitIndex;
	planet.number = number;
	planet.id = star.id * 100 + index + 1;
	planet.star = &star;

	if(orbitAround > 0) {
		planet.singularity |= EPlanetSingularity::Satellite;
		// 全部行星槽位已经分配，但只有前序行星可读。
		for(PlanetClassSimple& p: star.planets.first(index))
		{
			if(orbitAround == p.number && p.orbitAround == 0) {
				planet.orbitAroundPlanet = &p;
				p.moons = std::span(&p+1,&planet+1);
				if(orbitIndex > 1)
					p.singularity |= EPlanetSingularity::MultipleSatellites;
				break;
			}
		}
	}
	double num3 = dotNet35Random.NextDouble();
	double num4 = dotNet35Random.NextDouble();
	dotNet35Random.NextDouble();
	dotNet35Random.NextDouble();
	dotNet35Random.NextDouble();
	dotNet35Random.NextDouble();
	dotNet35Random.NextDouble();
	dotNet35Random.NextDouble();
	dotNet35Random.NextDouble();
	dotNet35Random.NextDouble();
	double num13 = dotNet35Random.NextDouble();
	double num14 = dotNet35Random.NextDouble();
	dotNet35Random.NextDouble();
	double num15 = dotNet35Random.NextDouble();
	float a = Mathf.Pow(1.2f,(float)(num3 * (num4 - 0.5) * 0.5));
	float f1;
	if(orbitAround == 0)
	{
		float b = ::orbitRadius[orbitIndex] * star.orbitScaler;
		float num16 = (float)(((double)a - 1.0) / (double)Mathf.Max(1.0f,b) + 1.0);
		f1 = b * num16;
	} else
		f1 = (float)(((1600.0 * (double)orbitIndex + 200.0) * (double)Mathf.Pow(star.orbitScaler,0.3f) * (double)Mathf.Lerp(a,1.0f,0.5f) + (double)GAS_PLANET_REAL_RADIUS) / 40000.0);
	planet.orbitRadius = f1;
	if((num15 < static_cast<double>(0.04f)))
		planet.singularity |= EPlanetSingularity::LaySide;
	float planet_sunDistance = orbitAround == 0 ? planet.orbitRadius : planet.orbitAroundPlanet->orbitRadius;
	planet.maxorbitRadius = orbitAround == 0 ? planet.orbitRadius : planet.orbitRadius + planet_sunDistance;

	if(orbitAround == 0 && orbitIndex <= 4 && !gasGiant)
	{
		if((num15 > static_cast<double>(0.96f)))
			planet.singularity |= EPlanetSingularity::TidalLocked;
		else if((num15 > static_cast<double>(0.93f)))
			planet.singularity |= EPlanetSingularity::TidalLocked2;
		else if((num15 > static_cast<double>(0.9f)))
			planet.singularity |= EPlanetSingularity::TidalLocked4;
	}
	if((num15 > 0.85) && (num15 <= 0.9))
		planet.singularity |= EPlanetSingularity::ClockwiseRotate;
	float habitableRadius = star.habitableRadius;
	float planet_temperatureBias = 0.0f;
	if(gasGiant)
	{
		planet.type = EPlanetType::Gas;
	} else
	{
		float num18 = Mathf.Ceil(star.galaxy->starCount * 0.29f);
		if(((double)num18 < 11.0))
			num18 = 11.0f;
		double num19 = (double)num18 - (double)star.galaxy->habitableCount;
		float num20 = (float)(star.galaxy->starCount - star.index);
		float num21 = 1000.0f;
		float f2 = 1000.0f;
		if(((double)habitableRadius > 0.0) && ((double)planet_sunDistance > 0.0))
		{
			f2 = planet_sunDistance / habitableRadius;
			num21 = Mathf.Abs(Mathf.Log(f2));
		}
		float num22 = Mathf.Clamp(Mathf.Sqrt(habitableRadius),1.0f,2.0f) - 0.04f;
		double num23 = (double)num20;
		float habitableFraction = (float)(num19 / num23);
		float habitableLerp = Mathf.Lerp(habitableFraction,0.35f,0.5f);
		float num24 = Mathf.Clamp(habitableLerp,0.08f,0.8f);
		float planet_habitableBias = num21 * num22;
		planet_temperatureBias = (float)(static_cast<double>(1.2f) / ((double)f2 + static_cast<double>(0.2f)) - 1.0);
		float probabilityBase = Mathf.Clamp01(planet_habitableBias / num24);
		float probabilityExponent = num24 * 10.0f;
		float num25 = Mathf.Pow(probabilityBase,probabilityExponent);
		if((num13 > (double)num25) && star.index > 0 || planet.orbitAround > 0 && planet.orbitIndex == 1 && star.index == 0)
		{
			planet.type = EPlanetType::Ocean;
			++star.galaxy->habitableCount;
		} else if(((double)f2 < static_cast<double>(0.833333f)))
		{
			float num26 = Mathf.Max(0.15f,(float)((double)f2 * 2.5 - static_cast<double>(0.85f)));
			planet.type = (num14 >= (double)num26) ? EPlanetType::Vocano : EPlanetType::Desert;
		} else if(((double)f2 < static_cast<double>(1.2f)))
		{
			planet.type = EPlanetType::Desert;
		} else
		{
			float num27 = (float)(static_cast<double>(0.9f) / (double)f2 - static_cast<double>(0.1f));
			planet.type = (num14 >= (double)num27) ? EPlanetType::Ice : EPlanetType::Desert;
		}
	}
	planet.temperatureBias = planet_temperatureBias;
	planet.type_mask = possible_planet_type_mask(planet.type,star.index == 0);
}

static float RandNormal(float averageValue,float standardDeviation,double r1,double r2) {
	return static_cast<float>(static_cast<double>(averageValue) + static_cast<double>(standardDeviation) * (float)(Math.Sqrt(-2.0 * Math.Log(1.0 - r1)) * Math.Sin(2.0 * Math.PI * r2)));
}

static uint8_t get_star_type_id(const EStarType type, const ESpectrType spectr) {
	switch(type) {
		case EStarType::MainSeqStar:
		if(spectr != ESpectrType::X)
			return (uint8_t)spectr;
		else
			throw std::runtime_error("Unknown star type");
		case EStarType::GiantStar:
		if(spectr != ESpectrType::X)
			return (uint8_t)spectr + 7;
		else
			throw std::runtime_error("Unknown star type");
		case EStarType::WhiteDwarf:
		return 14;
		case EStarType::NeutronStar:
		return 15;
		case EStarType::BlackHole:
		return 16;
		default:
			throw std::runtime_error("Unknown star type");
	}
}

void StarClassSimple::init(GalaxyClassSimple& parent,int star_index,int star_seed,EStarType requested_type,ESpectrType requested_spectr) {
	index = star_index;
	planet_num = 0;
	id = index + 1;
	seed = star_seed;
	galaxy = &parent;
	type = requested_type;
	spectr = requested_spectr;
	state = EStarState::None;
	position = uPosition = VectorLF3::zero();
	distance = index == 0 ? 0.0f : 2.0f;
	resourceCoef = index == 0 ? 0.6f : 0.0f;

	constexpr uint32_t white_dwarf = uint32_t{1} << 14;
	constexpr uint32_t neutron_star = uint32_t{1} << 15;
	constexpr uint32_t black_hole = uint32_t{1} << 16;
	constexpr uint32_t all_spectra = (uint32_t{1} << ESpectrType::X) - 1;
	if(index == 0) {
		// 出生星的质量和年龄始终落在主序 G 型范围内。
		type_mask = uint32_t{1} << ESpectrType::G;
		return;
	}
	switch(requested_type) {
	case EStarType::BlackHole:
		type_mask = black_hole;
		break;
	case EStarType::NeutronStar:
		// 质量的上端舍入后可达到 18。
		type_mask = neutron_star | black_hole;
		break;
	case EStarType::WhiteDwarf:
		// 质量最多为 6，与中子星的分界为 7。
		type_mask = white_dwarf;
		break;
	case EStarType::GiantStar:
		// 年龄的上端舍入后可达到 1，此时按质量生成致密星。
		if(requested_spectr == ESpectrType::M)
			type_mask = (uint32_t{1} << (ESpectrType::M + 7)) | white_dwarf;
		else if(requested_spectr == ESpectrType::O)
			type_mask = (uint32_t{1} << (ESpectrType::O + 7)) | black_hole;
		else
			type_mask = (all_spectra << 7) | white_dwarf | neutron_star | black_hole;
		break;
	default:
		// 固定 M/O 的质量区间在温度换算后仍落在对应谱型内。
		type_mask = requested_spectr == ESpectrType::X ? all_spectra : uint32_t{1} << requested_spectr;
		break;
	}
}

void StarClassSimple::ensure_star() {
	if(state & EStarState::Initialized)
		return;
	const EStarType needtype = type;
	const ESpectrType needSpectr = spectr;
	StarClassSimple& star = *this;
	const GalaxyClassSimple& parent = *galaxy;
	star.type = EStarType::MainSeqStar;
	star.spectr = ESpectrType::X;
	star.luminosity = star.radius = star.habitableRadius = star.orbitScaler = 1.0f;
	star.dysonRadius = 10.0f;
	star.state = parent.is_combat_mode ? EStarState::None : (EStarState::DarkFogNest | EStarState::DarkFogBase);
	star.nest_num = star.base_num = star.maxHiveCount = star.darkfog_seed = 0;
	star.safetyFactor = star.color = 0.0f;
	star.upper_veins_point.fill(0);
	star.upper_veins_amount.fill(0);
	star.real_veins_point.fill(0);
	star.real_veins_amount.fill(0);
	star.planets = {};
	if(index == 0)
		init_birth(seed);
	else {
		DotNet35Random dotNet35Random1(seed);
		int seed1 = dotNet35Random1.Next();
		int Seed = dotNet35Random1.Next();
		dotNet35Random1.Next();
		star.planet_num_seed = dotNet35Random1.Next();
		DotNet35Random dotNet35Random2(Seed);
		double r1 = dotNet35Random2.NextDouble();
		double r2 = dotNet35Random2.NextDouble();
		double num2 = dotNet35Random2.NextDouble();
		double rn = dotNet35Random2.NextDouble();
		double rt = dotNet35Random2.NextDouble();
		double num3 = (dotNet35Random2.NextDouble() - 0.5) * 0.2;
		double num4 = dotNet35Random2.NextDouble() * 0.2 + 0.9;
		double y = dotNet35Random2.NextDouble() * 0.4 - 0.2;
		star.darkfog_seed = dotNet35Random2.Next();
		switch(needtype)
		{
		case EStarType::WhiteDwarf:
		star.mass = static_cast<float>(1.0 + static_cast<double>(static_cast<float>(r2)) * 5.0);
		break;
		case EStarType::NeutronStar:
		star.mass = static_cast<float>(7.0 + static_cast<double>(static_cast<float>(r1)) * 11.0);
		break;
		case EStarType::BlackHole:
		star.mass = static_cast<float>(18.0 + static_cast<double>(static_cast<float>(r1 * r2)) * 30.0);
		break;
		default: {
			float normal;
			if(needSpectr == ESpectrType::M)
				normal = -3.0f;
			else if(needSpectr == ESpectrType::O)
				normal = 3.0f;
			else {
				float level = (float)star.index / (float)(parent.starCount - 1);
				float num6 = Mathf.Lerp(-0.98f,0.88f,level);
				float averageValue = ((double)num6 >= 0.0) ? num6 + 0.65f : num6 - 0.65f;
				float standardDeviation = 0.33f;
				if(needtype == EStarType::GiantStar) {
					averageValue = (y > -0.08) ? -1.5f : 1.6f;
					standardDeviation = 0.3f;
				}
				normal = RandNormal(averageValue,standardDeviation,r1,r2);
			}
			float scaledNormal = ((double)normal <= 0.0) ? normal * 1.0f : normal * 2.0f;
			float p1 = (float)((double)Mathf.Clamp(scaledNormal,-2.4f,4.65f) + static_cast<double>(static_cast<float>(num3)) + 1.0);
			star.mass = Mathf.Pow(2.0f,p1);
			break;
		}
		}
		switch(needtype)
		{
		case EStarType::GiantStar:
		star.age = (float)(static_cast<double>(static_cast<float>(num2)) * static_cast<double>(0.04f) + static_cast<double>(0.96f));
		break;
		case EStarType::WhiteDwarf:
		case EStarType::NeutronStar:
		case EStarType::BlackHole:
		star.age = (float)(static_cast<double>(static_cast<float>(num2)) * static_cast<double>(0.4f) + 1.0);
		break;
		default:
		star.age = ((double)star.mass >= 0.5)
			? (((double)star.mass >= 0.8)
				? (float)(static_cast<double>(static_cast<float>(num2)) * static_cast<double>(0.7f) + static_cast<double>(0.2f))
				: (float)(static_cast<double>(static_cast<float>(num2)) * static_cast<double>(0.4f) + static_cast<double>(0.1f)))
			: (float)(static_cast<double>(static_cast<float>(num2)) * static_cast<double>(0.12f) + static_cast<double>(0.02f));
		break;
		}
		float num9 = static_cast<float>((1.0 - (double)Mathf.Pow(Mathf.Clamp01(star.age),20.0f) * 0.5) * star.mass);
		float star_temperature = (float)(Math.Pow((double)num9,0.56 + 0.14 / (Math.Log10((double)num9 + 4.0) / Math.Log10(5.0))) * 4450.0 + 1300.0);
		double num10 = Math.Log10(((double)star_temperature - 1300.0) / 4500.0) / Math.Log10(2.6) - 0.5;
		if((num10 < 0.0))
			num10 *= 4.0;
		if((num10 > 2.0))
			num10 = 2.0;
		else if((num10 < -4.0))
			num10 = -4.0;
		star.spectr = (ESpectrType)Mathf.RoundToInt((float)num10 + 4.0f);
		star.color = Mathf.Clamp01(static_cast<float>((static_cast<double>(static_cast<float>(num10)) + 3.5) * static_cast<double>(0.2f)));
		star.luminosity = Mathf.Pow(num9,0.7f);
		// 巨星分支会在 SetStarAge 中直接覆盖半径。
		if(!(star.age >= 0.96f && star.age < 1.0f)) {
			double radiusScale = Math.Pow(2.0,y);
			star.radius = (float)(Math.Pow((double)star.mass,0.4) * radiusScale);
		}
		float p2 = (float)num10 + 2.0f;
		star.habitableRadius = Mathf.Pow(1.7f,p2) + 0.25f * 1.0f;
		star.orbitScaler = Mathf.Pow(1.35f,p2);
		if(((double)star.orbitScaler < 1.0))
			star.orbitScaler = Mathf.Lerp(star.orbitScaler,1.0f,0.6f);
		star.SetStarAge(rn,rt);
		float dysonRadius = star.orbitScaler * 0.28f;
		if(((double)dysonRadius * 40000.0 < (double)radius * 1200 * 1.5)) //TODO: 这里需要跟游戏真值对照，radius的舍入顺序
			dysonRadius = (float)((double)radius * 1200 * 1.5 / 40000.0);
		star.dysonRadius = std::round(dysonRadius * 800) * 100;
		star.luminosity = Mathf.Round((float)Math.Pow(star.luminosity,0.33000001311302185) * 1000.0f) / 1000.0f; //必须在SetStarAge之后再修正
		}
	star.type_id = get_star_type_id(star.type, star.spectr);
	star.type_mask = uint32_t{1} << star.type_id;
	star.state |= EStarState::Initialized;
}

void StarClassSimple::init_birth(int seed) {
	StarClassSimple& birthStar = *this;
	DotNet35Random dotNet35Random1(seed);
	int seed1 = dotNet35Random1.Next();
	int Seed = dotNet35Random1.Next();
	DotNet35Random dotNet35Random2(Seed);
	double r1 = dotNet35Random2.NextDouble();
	double r2 = dotNet35Random2.NextDouble();
	double num1 = dotNet35Random2.NextDouble();
	double rn = dotNet35Random2.NextDouble();
	double rt = dotNet35Random2.NextDouble();
	double num2 = dotNet35Random2.NextDouble() * 0.2 + 0.9;
	double num3 = Math.Pow(2.0,dotNet35Random2.NextDouble() * 0.4 - 0.2);
	birthStar.darkfog_seed = dotNet35Random2.Next();
	float p1 = Mathf.Clamp((RandNormal(0.0f,0.08f,r1,r2)),-0.2f,0.2f);
	birthStar.mass = Mathf.Pow(2.0f,p1);
	birthStar.age = (float)(num1 * 0.4 + 0.3);
	float num4 = static_cast<float>((1.0 - (double)Mathf.Pow(Mathf.Clamp01(birthStar.age),20.0f) * 0.5) * birthStar.mass);
	float star_temperature = (float)(Math.Pow((double)num4,0.56 + 0.14 / (Math.Log10((double)num4 + 4.0) / Math.Log10(5.0))) * 4450.0 + 1300.0);
	double num5 = Math.Log10(((double)star_temperature - 1300.0) / 4500.0) / Math.Log10(2.6) - 0.5;
	if((num5 < 0.0))
		num5 *= 4.0;
	if((num5 > 2.0))
		num5 = 2.0;
	else if((num5 < -4.0))
		num5 = -4.0;
	birthStar.spectr = (ESpectrType)Mathf.RoundToInt((float)num5 + 4.0f);
	birthStar.color = Mathf.Clamp01(static_cast<float>((static_cast<double>(static_cast<float>(num5)) + 3.5) * static_cast<double>(0.2f)));
	birthStar.luminosity = Mathf.Pow(num4,0.7f);
	birthStar.radius = (float)(Math.Pow((double)birthStar.mass,0.4) * num3);
	float p2 = (float)num5 + 2.0f;
	birthStar.habitableRadius = Mathf.Pow(1.7f,p2) + 0.2f;
	birthStar.orbitScaler = Mathf.Pow(1.35f,p2);
	if(((double)birthStar.orbitScaler < 1.0))
		birthStar.orbitScaler = Mathf.Lerp(birthStar.orbitScaler,1.0f,0.6f);
	birthStar.SetStarAge(rn,rt);
	float dysonRadius = birthStar.orbitScaler * 0.28f;
	if(((double)dysonRadius * 40000.0 < (double)radius * 1200 * 1.5))
		dysonRadius = (float)((double)radius * 1200 * 1.5 / 40000.0);
	birthStar.dysonRadius = std::round(dysonRadius * 800) * 100;
	birthStar.luminosity = Mathf.Round((float)Math.Pow(birthStar.luminosity,0.33000001311302185) * 1000.0f) / 1000.0f; //必须在SetStarAge之后再修正
}

void StarClassSimple::init_planets() {
	ensure_planet_count();
	const std::size_t offset = galaxy->planets.size();
	galaxy->planets.resize(offset + planet_num);
	planets = std::span<PlanetClassSimple>(galaxy->planets.data() + offset,planet_num);
	// 调用者保证前序恒星已完成行星初始化，宜居数量可直接沿用星系累计值。
	DotNet35Random dotNet35Random1(this->seed);
	dotNet35Random1.Next();
	dotNet35Random1.Next();
	dotNet35Random1.Next();
	DotNet35Random dotNet35Random2(dotNet35Random1.Next());
	double num1 = dotNet35Random2.NextDouble();
	double num2 = dotNet35Random2.NextDouble();
	double num3 = dotNet35Random2.NextDouble();
	double num4 = dotNet35Random2.NextDouble();
	double num5 = dotNet35Random2.NextDouble();
	double num6 = dotNet35Random2.NextDouble() * 0.2 + 0.9;
	double num7 = dotNet35Random2.NextDouble() * 0.2 + 0.9;
	if(this->type == EStarType::BlackHole)
	{
		int info_seed = dotNet35Random2.Next();
		int gen_seed = dotNet35Random2.Next();
		planets[0].init(*this,0,0,3,1,false,info_seed,gen_seed);
	} else if(this->type == EStarType::NeutronStar)
	{
		int info_seed = dotNet35Random2.Next();
		int gen_seed = dotNet35Random2.Next();
		planets[0].init(*this,0,0,3,1,false,info_seed,gen_seed);
	} else if(this->type == EStarType::WhiteDwarf)
	{
		if(num1 < static_cast<double>(0.7f))
		{
			int info_seed = dotNet35Random2.Next();
			int gen_seed = dotNet35Random2.Next();
			planets[0].init(*this,0,0,3,1,false,info_seed,gen_seed);
		} else
		{
			if(num2 < static_cast<double>(0.3f))
			{
				int info_seed1 = dotNet35Random2.Next();
				int gen_seed1 = dotNet35Random2.Next();
				planets[0].init(*this,0,0,3,1,false,info_seed1,gen_seed1);
				int info_seed2 = dotNet35Random2.Next();
				int gen_seed2 = dotNet35Random2.Next();
				planets[1].init(*this,1,0,4,2,false,info_seed2,gen_seed2);
			} else
			{
				int info_seed3 = dotNet35Random2.Next();
				int gen_seed3 = dotNet35Random2.Next();
				planets[0].init(*this,0,0,4,1,true,info_seed3,gen_seed3);
				int info_seed4 = dotNet35Random2.Next();
				int gen_seed4 = dotNet35Random2.Next();
				planets[1].init(*this,1,1,1,1,false,info_seed4,gen_seed4);
			}
		}
	} else if(this->type == EStarType::GiantStar)
	{
		if(num1 < static_cast<double>(0.3f))
		{
			int info_seed = dotNet35Random2.Next();
			int gen_seed = dotNet35Random2.Next();
			planets[0].init(*this,0,0,num3 > 0.5 ? 3 : 2,1,false,info_seed,gen_seed);
		} else if(num1 < 0.800000011920929)
		{
			if(num2 < 0.25)
			{
				int info_seed5 = dotNet35Random2.Next();
				int gen_seed5 = dotNet35Random2.Next();
				planets[0].init(*this,0,0,num3 > 0.5 ? 3 : 2,1,false,info_seed5,gen_seed5);
				int info_seed6 = dotNet35Random2.Next();
				int gen_seed6 = dotNet35Random2.Next();
				planets[1].init(*this,1,0,num3 > 0.5 ? 4 : 3,2,false,info_seed6,gen_seed6);
			} else
			{
				int info_seed7 = dotNet35Random2.Next();
				int gen_seed7 = dotNet35Random2.Next();
				planets[0].init(*this,0,0,3,1,true,info_seed7,gen_seed7);
				int info_seed8 = dotNet35Random2.Next();
				int gen_seed8 = dotNet35Random2.Next();
				planets[1].init(*this,1,1,1,1,false,info_seed8,gen_seed8);
			}
		} else
		{
			if(num2 < static_cast<double>(0.15f))
			{
				int info_seed9 = dotNet35Random2.Next();
				int gen_seed9 = dotNet35Random2.Next();
				planets[0].init(*this,0,0,num3 > 0.5 ? 3 : 2,1,false,info_seed9,gen_seed9);
				int info_seed10 = dotNet35Random2.Next();
				int gen_seed10 = dotNet35Random2.Next();
				planets[1].init(*this,1,0,num3 > 0.5 ? 4 : 3,2,false,info_seed10,gen_seed10);
				int info_seed11 = dotNet35Random2.Next();
				int gen_seed11 = dotNet35Random2.Next();
				planets[2].init(*this,2,0,num3 > 0.5 ? 5 : 4,3,false,info_seed11,gen_seed11);
			} else if(num2 < 0.75)
			{
				int info_seed12 = dotNet35Random2.Next();
				int gen_seed12 = dotNet35Random2.Next();
				planets[0].init(*this,0,0,num3 > 0.5 ? 3 : 2,1,false,info_seed12,gen_seed12);
				int info_seed13 = dotNet35Random2.Next();
				int gen_seed13 = dotNet35Random2.Next();
				planets[1].init(*this,1,0,4,2,true,info_seed13,gen_seed13);
				int info_seed14 = dotNet35Random2.Next();
				int gen_seed14 = dotNet35Random2.Next();
				planets[2].init(*this,2,2,1,1,false,info_seed14,gen_seed14);
			} else
			{
				int info_seed15 = dotNet35Random2.Next();
				int gen_seed15 = dotNet35Random2.Next();
				planets[0].init(*this,0,0,num3 > 0.5 ? 4 : 3,1,true,info_seed15,gen_seed15);
				int info_seed16 = dotNet35Random2.Next();
				int gen_seed16 = dotNet35Random2.Next();
				planets[1].init(*this,1,1,1,1,false,info_seed16,gen_seed16);
				int info_seed17 = dotNet35Random2.Next();
				int gen_seed17 = dotNet35Random2.Next();
				planets[2].init(*this,2,1,2,2,false,info_seed17,gen_seed17);
			}
		}
	} else
	{
		double pGas[6];
		if(this->index == 0)
		{
			pGas[0] = 0.0;
			pGas[1] = 0.0;
			pGas[2] = 0.0;
		} else if(this->spectr == ESpectrType::M)
		{
			if(planet_num <= 3)
			{
				pGas[0] = 0.2;
				pGas[1] = 0.2;
			} else
			{
				pGas[0] = 0.0;
				pGas[1] = 0.2;
				pGas[2] = 0.3;
			}
		} else if(this->spectr == ESpectrType::K)
		{
			if(planet_num <= 3)
			{
				pGas[0] = 0.18;
				pGas[1] = 0.18;
			} else
			{
				pGas[0] = 0.0;
				pGas[1] = 0.18;
				pGas[2] = 0.28;
				pGas[3] = 0.28;
			}
		} else if(this->spectr == ESpectrType::G)
		{
			if(planet_num <= 3)
			{
				pGas[0] = 0.18;
				pGas[1] = 0.18;
			} else
			{
				pGas[0] = 0.0;
				pGas[1] = 0.2;
				pGas[2] = 0.3;
				pGas[3] = 0.3;
			}
		} else if(this->spectr == ESpectrType::F)
		{
			if(planet_num <= 3)
			{
				pGas[0] = 0.2;
				pGas[1] = 0.2;
			} else
			{
				pGas[0] = 0.0;
				pGas[1] = 0.22;
				pGas[2] = 0.31;
				pGas[3] = 0.31;
			}
		} else if(this->spectr == ESpectrType::A)
		{
			if(planet_num <= 3)
			{
				pGas[0] = 0.2;
				pGas[1] = 0.2;
			} else
			{
				pGas[0] = 0.1;
				pGas[1] = 0.28;
				pGas[2] = 0.3;
				pGas[3] = 0.35;
			}
		} else if(this->spectr == ESpectrType::B)
		{
			if(planet_num <= 3)
			{
				pGas[0] = 0.2;
				pGas[1] = 0.2;
			} else
			{
				pGas[0] = 0.1;
				pGas[1] = 0.22;
				pGas[2] = 0.28;
				pGas[3] = 0.35;
				pGas[4] = 0.35;
			}
		} else if(this->spectr == ESpectrType::O)
		{
			pGas[0] = 0.1;
			pGas[1] = 0.2;
			pGas[2] = 0.25;
			pGas[3] = 0.3;
			pGas[4] = 0.32;
			pGas[5] = 0.35;
		}
		int num8 = 0;
		int num9 = 0;
		int orbitAround = 0;
		int num10 = 1;
		for(int index = 0; index < planet_num; ++index)
		{
			int info_seed = dotNet35Random2.Next();
			int gen_seed = dotNet35Random2.Next();
			double num11 = dotNet35Random2.NextDouble();
			double num12 = dotNet35Random2.NextDouble();
			bool gasGiant = false;
			if(orbitAround == 0)
			{
				++num8;
				if(index < planet_num - 1 && (num11 < pGas[index]))
				{
					gasGiant = true;
					if(num10 < 3)
						num10 = 3;
				}
				for(; this->index != 0 || num10 != 3; ++num10)
				{
					int num13 = planet_num - index;
					int num14 = 9 - num10;
					if(num14 > num13)
					{
						float a = (float)num13 / (float)num14;
						float num15 = num10 <= 3 ? Mathf.Lerp(a,1.0f,0.15f) + 0.01f : Mathf.Lerp(a,1.0f,0.45f) + 0.01f;
						const double orbitRoll = dotNet35Random2.NextDouble(); if((orbitRoll < (double)num15))
							goto label_62;
					} else
						goto label_62;
				}
				gasGiant = true;
			} else
			{
				++num9;
				gasGiant = false;
			}
			label_62:
			planets[index].init(*this,index,orbitAround,orbitAround == 0 ? num10 : num9,orbitAround == 0 ? num8 : num9,gasGiant,info_seed,gen_seed);
			++num10;
			if(gasGiant)
			{
				orbitAround = num8;
				num9 = 0;
			}
			if(num9 >= 1 && (num12 < 0.8))
			{
				orbitAround = 0;
				num9 = 0;
			}
		}
	}
	state |= EStarState::Planets;
	// 整颗恒星完成后才发布前缀，判断器不会访问尚未 init 的行星槽位。
	galaxy->generated_stars = this->index+1;
	galaxy->generated_planets += planet_num;
}

void StarClassSimple::set_vein_mask() {
	vein_mask = 0;
	for(const PlanetClassSimple& planet : planets) {
		vein_mask |= planet.vein_mask;
	}
}

void StarClassSimple::ensure_themes() {
	ensure_planets();
	if(!planets.empty())
		planets.back().ensure_theme();
}

static float initial_hive_safety(const StarClassSimple& star,double roll) {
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

static void generate_initial_nests(StarClassSimple& star,bool is_birth_star,float initial_colonize,float max_density) {
	DotNet35Random random(star.darkfog_seed);
	const double safety_roll = random.NextDouble();
	star.safetyFactor = is_birth_star
		? static_cast<float>(static_cast<double>(0.847f) + static_cast<double>(static_cast<float>(safety_roll)) * 0.026f)
		: initial_hive_safety(star,safety_roll);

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
		// 首次抽样后，出生恒星最多重抽 16 次，其他恒星最多重抽 64 次。
		int retries = is_birth_star ? 16 : 64;
		do {
			const double r1 = random.NextDouble();
			const double r2 = random.NextDouble();
			count = static_cast<int>(static_cast<double>(RandNormal(average,deviation,r1,r2)) + 0.5);
		} while(retries-- > 0 && (count < 0 || count > max_hive_count));
		count = std::clamp(count,min_count,max_hive_count);
	}
	if(star.type == EStarType::BlackHole) {
		const int minimum = static_cast<int>(static_cast<double>(max_density) * 1000.0 + density_roll + 0.5) / 1000;
		count = std::max(count,std::max(1,minimum));
	}
	// SpaceSector.SetForNewGame 只在前 100 颗恒星创建初始巢穴。
	star.nest_num = star.index < 100 ? count : 0;
}

void StarClassSimple::ensure_nest() {
	ensure_star();
	if(state & EStarState::DarkFogNest)
		return;
	if(galaxy->is_combat_mode) {
		const bool is_birth_star = index == 0;
		if(!is_birth_star)
			galaxy->ensure_star_position();
		generate_initial_nests(*this,is_birth_star,galaxy->initial_colonize,galaxy->max_density);
	}
	state |= EStarState::DarkFogNest;
}

static int initial_growth_to_ticks(int growth_ticks,double build_speed) {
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

static int ticks_to_build_chances(int ticks,double build_speed) {
	const double early_speed = std::max(build_speed,1.0);
	if(ticks < 3600)
		return static_cast<int>(ticks * early_speed + 0.9999);
	return static_cast<int>(3600.0 * early_speed + (ticks - 3600) * build_speed + 0.9999);
}

static float virtual_hive_matter_demand(int chances) {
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

static int initial_hive_seed(int star_seed,int hive_index) {
	std::uint32_t seed = static_cast<std::uint32_t>(star_seed) * 305419896u + static_cast<std::uint32_t>(hive_index);
	if(seed == 0x80000000u)
		seed = 0;
	if(seed > 0x80000000u)
		seed = 0u - seed;
	return static_cast<int>(seed & 0x0FFFFFFFu);
}

static Vector3 initial_relay_bias(const PlanetClassSimple& planet,bool is_birth_planet) {
	DotNet35Random random(planet.seed);
	for(int i = 0; i < 4; ++i)
		random.Next();
	const int birth_seed = random.Next();
	if(is_birth_planet) {
		Vector3 birth_point;
		planet_algorithm_detail::with_algorithm(planet.algoId,[&](PlanetAlgorithm& algorithm) {
			algorithm.GenerateTerrain(planet);
			birth_point = std::get<0>(algorithm.GenBirthPoints(planet,birth_seed,planet.star->uPosition));
		});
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

static double initial_relay_distance_squared(const Vector3& landing,double x,double y,double z) {
	const Vector3 delta(static_cast<float>(landing.x - x),static_cast<float>(landing.y - y),static_cast<float>(landing.z - z));
	return static_cast<double>(delta.x) * delta.x + static_cast<double>(delta.y) * delta.y
		+ static_cast<double>(delta.z) * delta.z;
}

static void place_initial_relay(SystemRandom& random,const Vector3& bias,float radius,std::vector<Vector3>& landings) {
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
			const double distance_squared = initial_relay_distance_squared(landing,x,y,z);
			if(distance_squared < 11664.0f) {
				occupied = true;
				break;
			}
		}
		if(!occupied) {
			landings.emplace_back(static_cast<float>(x),static_cast<float>(y),static_cast<float>(z));
			random.Next(250001); // 中继站建造器能量。
			return;
		}
	}
}

void StarClassSimple::ensure_bases() {
	if(state & EStarState::DarkFogBase)
		return;
	ensure_nest();
	if(nest_num == 0) {
		state |= EStarState::DarkFogBase;
		return;
	}

	ensure_themes();
	const float max_density = galaxy->max_density;
	const float initial_growth = galaxy->initial_growth;
	const double build_speed = static_cast<double>(galaxy->growth_speed_factor) / 2.0;
	struct RelayLandings {
		std::vector<Vector3> positions;
		Vector3 bias;
		bool bias_ready = false;
	};
	std::vector<RelayLandings> landings(planets.size());
	int hive_adjustment = 2 - nest_num;
	hive_adjustment = std::max(hive_adjustment >= 0 ? hive_adjustment * 2 : (hive_adjustment - 2) / 2,-3);
	const int planet_limit = std::max(maxHiveCount > 5 ? 12 - maxHiveCount : 7,1);
	const double danger = 1.0 - safetyFactor;
	const float growth = Mathf.Pow(static_cast<float>(danger),1.4f);
	const float relay_factor = static_cast<float>((danger * 0.6f + 0.8f)
		* (1.0 + 0.125f * (static_cast<double>(max_density) - 1.0)));
	for(int hive_index = 0; hive_index < nest_num; ++hive_index) {
		const int hive_seed = initial_hive_seed(seed,hive_index);
		int table_seed = hive_seed & 0xFFFF;
		int ticks = 600 + static_cast<int>(static_cast<double>(growth) * 72000.0) + RandomTable::Integer(table_seed,600);
		ticks = static_cast<int>(static_cast<double>(ticks) * initial_growth);
		ticks = std::max(4,initial_growth_to_ticks(ticks,build_speed));
		const int chances = ticks_to_build_chances(ticks,build_speed);
		const float matter = virtual_hive_matter_demand(chances);
		const float relay_demand = static_cast<float>((static_cast<double>(matter) + 20.0) / 60.0 * relay_factor);
		const int ceiling = Mathf.CeilToInt(relay_demand);
		int quota = ceiling + ticks / 54000 + hive_adjustment;
		const int relay_limit = (ticks - 300) / 600;
		quota = std::min(quota,relay_limit);

		SystemRandom random(hive_seed);
		for(int i = 0; i < planet_num; ++i) {
			const PlanetClassSimple& planet = planets[i];
			if(planet.type == EPlanetType::Gas)
				continue;
			const bool is_birth_planet = planet.id == galaxy->birthPlanetId;
			const bool is_last_planet = i == planet_num - 1;
			const int count = std::min({is_birth_planet ? 1 : (is_last_planet ? quota : (quota + 1) / 2),planet_limit,relay_limit});
			quota -= count;
			if(count <= 0)
				continue;

			RelayLandings& landing = landings[i];
			if(!landing.bias_ready) {
				landing.bias = initial_relay_bias(planet,is_birth_planet);
				landing.bias_ready = true;
			}
			for(int j = 0; j < count; ++j)
				place_initial_relay(random,landing.bias,NORMAL_PLANET_REAL_RADIUS + 70.0f,landing.positions);
		}
	}

	for(int i = 0; i < planet_num; ++i) {
		planets[i].base_num = static_cast<int>(landings[i].positions.size());
		base_num += planets[i].base_num;
	}
	state |= EStarState::DarkFogBase;
}

void StarClassSimple::SetStarAge(double rn,double rt) {
	float num1 = (float)(rn * 0.1 + 0.95);
	float num2 = (float)(rt * 0.4 + 0.8);
	if(((double)this->age >= 1.0))
	{
		if(((double)this->mass >= 18.0))
		{
			this->type = EStarType::BlackHole;
			this->color = 1.0f;
			this->spectr = ESpectrType::X;
			this->mass = static_cast<float>(static_cast<double>(this->mass) * (static_cast<double>(2.5f) * num2));
			this->radius *= 1.0f;
			this->luminosity = static_cast<float>(static_cast<double>(this->luminosity) * (static_cast<double>(0.001f) * num1));
			this->habitableRadius = 0.0f;
		} else if(((double)this->mass >= 7.0))
		{
			this->type = EStarType::NeutronStar;
			this->color = 1.0f;
			this->spectr = ESpectrType::X;
			this->mass = static_cast<float>(static_cast<double>(this->mass) * (static_cast<double>(0.2f) * num1));
			this->radius *= 0.15f;
			this->luminosity = static_cast<float>(static_cast<double>(this->luminosity) * (static_cast<double>(0.1f) * num1));
			this->habitableRadius = 0.0f;
			this->orbitScaler = static_cast<float>(static_cast<double>(this->orbitScaler) * (static_cast<double>(1.5f) * num1));
		} else
		{
			this->type = EStarType::WhiteDwarf;
			this->color = 0.7f;
			this->spectr = ESpectrType::X;
			this->mass = static_cast<float>(static_cast<double>(this->mass) * (static_cast<double>(0.2f) * num1));
			this->radius *= 0.2f;
			this->luminosity = static_cast<float>(static_cast<double>(this->luminosity) * (static_cast<double>(0.04f) * num2));
			this->habitableRadius = static_cast<float>(static_cast<double>(this->habitableRadius) * (static_cast<double>(0.15f) * num2));
		}
	} else
	{
		if(((double)this->age < static_cast<double>(0.96f)))
			return;
		float num4 = (float)(Math.Pow(5.0,Math.Abs(Math.Log10((double)this->mass) - 0.7)) * 5.0);
		if(((double)num4 > 10.0))
			num4 = (float)(((double)Mathf.Log(num4 * 0.1f) + 1.0) * 10.0);
		float num5 = (float)(1.0 - (double)Mathf.Pow(this->age,30.0f) * 0.5);
		this->type = EStarType::GiantStar;
		this->mass = num5 * this->mass;
		this->radius = num4 * num2;
		this->luminosity = 1.6f * this->luminosity;
		this->habitableRadius = 9.0f * this->habitableRadius;
		this->orbitScaler = 3.3f * this->orbitScaler;
	}
}

void GalaxyClassSimple::init(const SeedStruct& input) {
	is_combat_mode = input.is_combat_mode;
	initial_colonize = is_combat_mode ? dark_fog_initial_colonize_rates[input.initial_colonize_index] : 0.0f;
	max_density = is_combat_mode ? dark_fog_max_density_rates[input.max_density_index] : 0.0f;
	initial_growth = is_combat_mode ? dark_fog_initial_growth_rates[input.initial_growth_index] : 0.0f;
	growth_speed_factor = is_combat_mode ? dark_fog_growth_speed_factors[input.growth_speed_factor_index] : 0.0f;
	int galaxySeed = input.seed_id;
	int starNum = input.star_num;
	float resource_rate = resource_rates[input.resource_index];
	generated_stars = 0;
	generated_planets = 0;
	upper_veins_point.fill(0);
	upper_veins_amount.fill(0);
	real_veins_point.fill(0);
	real_veins_amount.fill(0);
	birthPlanetId = 0;
	planet_count = 0;
	seed = galaxySeed;
	starCount = starNum;
	resource_multiplier = resource_rate;
	is_infinite_resource = resource_multiplier >= 99.5f;
	is_rare_resource = resource_multiplier <= 0.1001f;
	is_gen_position = false;

	DotNet35Random dotNet35Random(galaxySeed);
	dotNet35Random.Next();
	stars.clear();
	planets.clear();
	// 每颗恒星最多六颗行星，预留容量以保持行星指针和 span 稳定。
	planets.reserve(std::size_t(starCount) * 6);
	stars.resize(starCount);
	habitableCount = 0;
	float num1 = (float)dotNet35Random.NextDouble();
	float num2 = (float)dotNet35Random.NextDouble();
	float num3 = (float)dotNet35Random.NextDouble();
	float num4 = (float)dotNet35Random.NextDouble();

	int num5 = Mathf.CeilToInt((float)(static_cast<double>(0.01f) * (double)starCount + (double)num1 * static_cast<double>(0.3f)));
	int num6 = Mathf.CeilToInt((float)(static_cast<double>(0.01f) * (double)starCount + (double)num2 * static_cast<double>(0.3f)));
	int num7 = Mathf.CeilToInt((float)(static_cast<double>(0.016f) * (double)starCount + (double)num3 * static_cast<double>(0.4f)));
	int num8 = Mathf.CeilToInt((float)(static_cast<double>(0.013f) * (double)starCount + (double)num4 * static_cast<double>(1.4f)));
	int num9 = starCount - num5;
	int num10 = num9 - num6;
	int num11 = num10 - num7;
	int num12 = (num11 - 1) / num8;
	int num13 = num12 / 2;
	for(int index = 0; index < starCount; ++index) {
		StarClassSimple& star = stars[index];
		int seed = dotNet35Random.Next();
		if(index == 0)
			star.init(*this,index,seed,EStarType::MainSeqStar,ESpectrType::X);
		else {
			ESpectrType needSpectr = ESpectrType::X;
			if(index == 3)
				needSpectr = ESpectrType::M;
			else if(index == num11 - 1)
				needSpectr = ESpectrType::O;
			EStarType needtype = EStarType::MainSeqStar;
			if(index % num12 == num13)
				needtype = EStarType::GiantStar;
			if(index >= num9)
				needtype = EStarType::BlackHole;
			else if(index >= num10)
				needtype = EStarType::NeutronStar;
			else if(index >= num11)
				needtype = EStarType::WhiteDwarf;
			star.init(*this,index,seed,needtype,needSpectr);
		}
	}
}

static int get_star_planet_num(const StarClassSimple& star) {
	if(star.index == 0)
		return 4;
	DotNet35Random planet_random(star.planet_num_seed);
	double num1 = planet_random.NextDouble();
	if(star.type == EStarType::BlackHole || star.type == EStarType::NeutronStar) return 1;
	if(star.type == EStarType::WhiteDwarf) return num1 < static_cast<double>(0.7f) ? 1 : 2;
	if(star.type == EStarType::GiantStar) return num1 < static_cast<double>(0.3f) ? 1 : (num1 < 0.800000011920929 ? 2 : 3);
	switch(star.spectr) {
	case ESpectrType::M: return num1 >= 0.1 ? (num1 >= 0.3 ? (num1 >= 0.8 ? 4 : 3) : 2) : 1;
	case ESpectrType::K: return num1 >= 0.1 ? (num1 >= 0.2 ? (num1 >= 0.7 ? (num1 >= 0.95 ? 5 : 4) : 3) : 2) : 1;
	case ESpectrType::G: return num1 >= 0.4 ? (num1 >= 0.9 ? 5 : 4) : 3;
	case ESpectrType::F: return num1 >= 0.35 ? (num1 >= 0.8 ? 5 : 4) : 3;
	case ESpectrType::A: return num1 >= 0.3 ? (num1 >= 0.75 ? 5 : 4) : 3;
	case ESpectrType::B: return num1 >= 0.3 ? (num1 >= 0.75 ? 6 : 5) : 4;
	case ESpectrType::O: return num1 >= 0.5 ? 6 : 5;
	default: return 1;
	}
}

void StarClassSimple::ensure_planet_count() {
	if(planet_num == 0) {
		ensure_star();
		planet_num = get_star_planet_num(*this);
	}
}

void GalaxyClassSimple::ensure_planet_count() {
	if(planet_count == 0)
		for(StarClassSimple& star : stars) {
			star.ensure_planet_count();
			planet_count += star.planet_num;
		}
}

struct StarPositionScratch {
	double x[256]{},y[256]{},z[256]{};
#ifdef __AVX2__
	alignas(32) float fx[256]{},fy[256]{},fz[256]{};
#endif
	void store(int i,double px,double py,double pz) {
		x[i] = px;
		y[i] = py;
		z[i] = pz;
#ifdef __AVX2__
		fx[i] = static_cast<float>(px);
		fy[i] = static_cast<float>(py);
		fz[i] = static_cast<float>(pz);
#endif
	}
};

static bool CheckCollision(int count,const StarPositionScratch& points,double x,double y,double z,double min_dist_square) {
#ifdef __AVX2__
	const __m256 vx = _mm256_set1_ps(static_cast<float>(x));
	const __m256 vy = _mm256_set1_ps(static_cast<float>(y));
	const __m256 vz = _mm256_set1_ps(static_cast<float>(z));
	// 坐标绝对值小于 1024，距离 2 附近的平方和向上舍入误差小于 0.001。
	const __m256 limit = _mm256_set1_ps(static_cast<float>(min_dist_square) + 0.001f);
	for(int base = (count-1) & ~7;base >= 0;base -= 8) {
		const __m256 dx = _mm256_sub_ps(vx,_mm256_load_ps(points.fx+base));
		const __m256 dy = _mm256_sub_ps(vy,_mm256_load_ps(points.fy+base));
		const __m256 dz = _mm256_sub_ps(vz,_mm256_load_ps(points.fz+base));
		const __m256 xy = _mm256_add_ps(_mm256_mul_ps(dx,dx),_mm256_mul_ps(dy,dy));
		const __m256 square = _mm256_add_ps(xy,_mm256_mul_ps(dz,dz));
		unsigned int mask = _mm256_movemask_ps(_mm256_cmp_ps(square,limit,_CMP_LT_OQ));
		while(mask) {
			const int i = base + std::countr_zero(mask);
			if(i >= count)
				break;
			const double ex = x - points.x[i];
			const double ey = y - points.y[i];
			const double ez = z - points.z[i];
			if(ex*ex + ey*ey + ez*ez < min_dist_square)
				return true;
			mask &= mask-1;
		}
	}
#else
	for(int i = 0;i < count;++i) {
		const double dx = x - points.x[i];
		const double dy = y - points.y[i];
		const double dz = z - points.z[i];
		if(dx*dx + dy*dy + dz*dz < min_dist_square)
			return true;
	}
#endif
	return false;
}

static std::shared_ptr<const StarPositionData> generate_star_positions(int seed,int target_count) {
	DotNet35Random dotNet35Random1(seed);
	constexpr int iterCount = 4;
	constexpr double minDist = 2.0;
	constexpr double minStepLen = 2.3;
	constexpr double maxStepLen = 3.5;
	constexpr double flatten = 0.18;
	StarPositionScratch points;
	double x2[8],y2[8],z2[8];
	int cur_num = 1;
	int cur_num_2 = 0;
	int maxCount = (target_count - 1) * iterCount + 1;

	double minDistSquare = minDist * minDist;
	DotNet35RandomLong dotNet35Random(dotNet35Random1.Next());
	double num1 = dotNet35Random.NextDouble();

	int num5 = (int)(num1 * 2.0 + 6.0);
	for(int index = 0; index < num5; ++index)
	{
		int num6 = 0;
		while(num6++ < 256)
		{
			double num7 = dotNet35Random.NextDouble() * 2.0 - 1.0;
			double num8 = (dotNet35Random.NextDouble() * 2.0 - 1.0) * flatten;
			double num9 = dotNet35Random.NextDouble() * 2.0 - 1.0;
			double num10 = dotNet35Random.NextDouble();
			double d = num7 * num7 + num8 * num8 + num9 * num9;
			if(d <= 1.0 && d >= 1E-08)
			{
				double num11 = Math.Sqrt(d);
				double num12 = (num10 * (maxStepLen - minStepLen) + minDist) / num11;
				double x = num7 * num12;
				double y = num8 * num12;
				double z = num9 * num12;
				if(!CheckCollision(cur_num,points,x,y,z,minDistSquare))
				{
					points.store(cur_num,x,y,z);
					x2[cur_num_2] = x;
					y2[cur_num_2] = y;
					z2[cur_num_2] = z;
					cur_num_2++;
					cur_num++;
					break;
				}
			}
		}
	}
	int num13 = 0;
	while(num13++ < 256)
	{
		for(int index = 0; index < cur_num_2; ++index)
		{
			if(dotNet35Random.NextDouble() <= 0.7)
			{
				int num14 = 0;
				while(num14++ < 256)
				{
					double num15 = dotNet35Random.NextDouble() * 2.0 - 1.0;
					double num16 = (dotNet35Random.NextDouble() * 2.0 - 1.0) * flatten;
					double num17 = dotNet35Random.NextDouble() * 2.0 - 1.0;
					double num18 = dotNet35Random.NextDouble();
					double d = num15 * num15 + num16 * num16 + num17 * num17;
					if(d <= 1.0 && d >= 1E-08)
					{
						double num19 = Math.Sqrt(d);
						double num20 = (num18 * (maxStepLen - minStepLen) + minDist) / num19;
						double x = x2[index] + num15 * num20;
						double y = y2[index] + num16 * num20;
						double z = z2[index] + num17 * num20;
						if(!CheckCollision(cur_num,points,x,y,z,minDistSquare))
						{
							x2[index] = x;
							y2[index] = y;
							z2[index] = z;
							points.store(cur_num,x,y,z);
							cur_num++;
							if(cur_num >= maxCount)
								goto finish_label;
							break;
						}
					}
				}
			}
		}
	}
	finish_label:

	if(cur_num < maxCount)
		throw std::runtime_error("Star position generation exhausted before producing the requested sampled coordinates");
	std::shared_ptr<StarPositionData> data = std::make_shared<StarPositionData>();
	data->seed_id = seed;
	data->valid_position_num = static_cast<std::uint8_t>(target_count);
	for(int i = 0;i < target_count;++i)
		data->positions[i] = VectorLF3(points.x[i*4],points.y[i*4],points.z[i*4]);
	return data;
}

std::shared_ptr<const StarPositionData> StarPositionCache::get(int seed_id,std::uint8_t need_position,std::uint8_t max_position) {
	if(max_position == 0)
		return generate_star_positions(seed_id,need_position);
	while(true) {
		std::shared_ptr<PositionFlight> flight;
		bool producer = false;
		{
			std::lock_guard<std::mutex> lock(mutex);
			for(std::size_t i = 0;i < cache.size();++i) {
				if(cache[i]->seed_id == seed_id && cache[i]->valid_position_num >= need_position) {
					std::shared_ptr<const StarPositionData> entry = std::move(cache[i]);
					for(std::size_t j = i;j > 0;--j)
						cache[j] = std::move(cache[j-1]);
					cache[0] = std::move(entry);
					return cache[0];
				}
			}
			auto found = inflight.find(seed_id);
			if(found != inflight.end())
				flight = found->second;
			else {
				flight = std::make_shared<PositionFlight>();
				inflight.emplace(seed_id,flight);
				producer = true;
			}
		}
		if(!producer) {
			// 不持管理锁等待；较大需求等前一轮结束后再登记升级。这种情况应该尽量避免
			std::shared_ptr<const StarPositionData> data = flight->future.get();
			if(data->valid_position_num >= need_position)
				return data;
			continue;
		}
		std::shared_ptr<const StarPositionData> data = generate_star_positions(seed_id,max_position);
		std::lock_guard<std::mutex> lock(mutex);
		std::size_t index = 0;
		while(index + 1 < cache.size() && cache[index]->seed_id != seed_id)
			++index;
		for(std::size_t j = index;j > 0;--j)
			cache[j] = std::move(cache[j-1]);
		cache[0] = data;
		flight->promise.set_value(data);
		inflight.erase(seed_id);
		return data;
	}
}

void GalaxyClassSimple::ensure_star_position() {
	if(is_gen_position)
		return;
	std::shared_ptr<const StarPositionData> position_data = StarPositionCache::get(seed,static_cast<std::uint8_t>(starCount),max_position);
	for(int i=0;i<starCount;i++) {
		StarClassSimple& star = stars[i];
		star.position = position_data->positions[i];
		star.uPosition = star.position * 2400000.0;
		star.distance = (star.position - stars[0].position).magnitude();
		if(i == 0)
			star.resourceCoef = 0.6f;
		else {
			float num1 = star.distance / 32.0f;
			if((double)num1 > 1.0)
				num1 = Mathf.Log(Mathf.Log(Mathf.Log(Mathf.Log(Mathf.Log(num1) + 1.0f) + 1.0f) + 1.0f) + 1.0f) + 1.0f;
			star.resourceCoef = Mathf.Pow(7.0f,num1) * 0.6f;
		}
	}
	is_gen_position = true;
}
