#include <algorithm>
#include <limits>
#include <span>
#include <stdexcept>

#include "src/max_flow.hpp"
#include "check_seed.hpp"
#include "check_seed_util.hpp"
#include "astro_class.hpp"


// 同一候选只计数一次；数量为零时不触发生成。
template<class T,class Check>
static bool check_count(std::span<T> candidates,int need,Check check) {
	int left = static_cast<int>(candidates.size());
	for(T& candidate : candidates) {
		if(need <= 0)
			return true;
		if(left < need)
			return false;
		left--;
		if(check(candidate))
			need--;
	}
	return need <= 0;
}

template<class T>
static std::span<T> candidate_range(std::span<T> candidates,std::uint8_t start_index,std::uint8_t end_index) {
	const std::size_t begin = std::min<std::size_t>(start_index,candidates.size());
	const std::size_t end = std::clamp<std::size_t>(end_index,begin,candidates.size());
	return candidates.subspan(begin,end-begin);
}

template<class Check>
static bool check_star_planets(StarClassSimple& star,const StarCondition& sc,const ConditionManager& manager,Check check) {
	for(std::size_t i=0;i<sc.planets.count;++i) {
		const PlanetCondition& pc = manager.planets[manager.references[sc.planets.begin+i].index];
		if(!pc.satisfy_num)
			continue;
		star.ensure_planet_count();
		const int begin = std::min<int>(pc.start_index,star.planet_num);
		const int end = std::clamp<int>(pc.end_index,begin,star.planet_num);
		if(end-begin < pc.satisfy_num)
			return false;
		star.ensure_planets();
		const std::span<PlanetClassSimple> candidates = star.planets.subspan(begin,end-begin);
		if(!check_count(candidates,pc.satisfy_num,[&](PlanetClassSimple& p) { return check(p,pc,manager); }))
			return false;
	}
	return true;
}

template<class Condition,class Points,class Amounts>
static uint16_t missing_veins(const Condition& condition,const Points& points,const Amounts& amounts) {
	uint16_t mask = 0;
	for(int i=0;i<14;++i)
		if(condition.veins_point[i] > points[i]
			|| (condition.need_veins_amount && condition.veins_amount[i] > amounts[i]))
			mask |= uint16_t(1 << i);
	return mask;
}

template<int Level>
static bool check_planet_level(PlanetClassSimple& planet,const PlanetCondition& condition,const ConditionManager& manager) {
	if((condition.singularity & planet.singularity) != condition.singularity)
		return false;
	if(!(condition.type & planet.type_mask))
		return false;
	if(condition.dsp_level || condition.type != 0xFFFFFFFF || condition.need_veins) {
		planet.ensure_theme();
		if(condition.dsp_level > planet.dsp_level)
			return false;
		if(!(condition.type & planet.type_mask))
			return false;
		if((planet.vein_mask & condition.need_veins) != condition.need_veins)
			return false;
	}
	if(condition.need_base) {
		planet.star->ensure_bases();
		if(planet.base_num < condition.min_base_num || planet.base_num > condition.max_base_num)
			return false;
	}
	// 先检查卫星，避免为已经不满足结构条件的母星生成地形。
	for(std::size_t i=0;i<condition.moons.count;++i) {
		const PlanetCondition& moon = manager.planets[manager.references[condition.moons.begin+i].index];
		if(!check_count(planet.moons,moon.satisfy_num,[&](PlanetClassSimple& p) { return check_planet_level<Level>(p,moon,manager); }))
			return false;
	}
	if constexpr(Level >= 3) {
		if(!condition.need_veins)
			return true;
		planet.ensure_upper_veins(condition.need_veins_amount);
		if(missing_veins(condition,planet.veins_point,planet.veins_amount))
			return false;
		if constexpr(Level == 4) {
			planet.ensure_real_veins();
			if(missing_veins(condition,planet.veins_point,planet.veins_amount))
				return false;
		}
	}
	return true;
}

static bool check_star_upper_veins(StarClassSimple& star,const StarCondition& sc) {
	// 恒星缓存由行星生成接口累加；已满足时无需继续生成其他行星。
	for(PlanetClassSimple& planet : star.planets) {
		uint16_t missing = missing_veins(sc,star.upper_veins_point,star.upper_veins_amount);
		if(!missing)
			break;
		if(planet.vein_mask & missing)
			planet.ensure_upper_veins(sc.need_veins_amount);
	}
	if(missing_veins(sc,star.upper_veins_point,star.upper_veins_amount))
		return false;
	return true;
}

static bool check_star_real_veins(StarClassSimple& star,const StarCondition& sc) {
	// 汇总恒星真实资源前，先补齐相关行星的上界。
	for(PlanetClassSimple& planet : star.planets) {
		if(planet.vein_mask & sc.need_veins)
			planet.ensure_upper_veins(sc.need_veins_amount);
	}
	if(missing_veins(sc,star.upper_veins_point,star.upper_veins_amount))
		return false;
	for(PlanetClassSimple& planet : star.planets) {
		uint16_t missing = missing_veins(sc,star.real_veins_point,star.real_veins_amount);
		if(!missing)
			return true;
		if(planet.vein_mask & missing)
			planet.ensure_real_veins();
		if(missing_veins(sc,star.upper_veins_point,star.upper_veins_amount))
			return false;
	}
	return !missing_veins(sc,star.real_veins_point,star.real_veins_amount);
}

template<int Level>
static bool check_star_level(StarClassSimple& star,const StarCondition& sc,const ConditionManager& manager) {
	if(!(sc.type & star.type_mask))
		return false;
	star.ensure_star();
	if(!(sc.type & star.type_mask) || sc.dyson_lumino > star.luminosity)
		return false;
	// 默认距离不限制支持范围内的星系，出生星距离无需生成位置。
	if(sc.distance < 999.0f && sc.distance > 0.0f && star.index != 0)
		star.galaxy->ensure_star_position();
	if(sc.distance < star.distance)
		return false;
	if(sc.need_nest) {
		star.ensure_nest();
		if(star.nest_num < sc.min_nest_num || star.nest_num > sc.max_nest_num)
			return false;
	}
	if constexpr(Level >= 2) {
		if(sc.need_veins) {
			star.ensure_themes();
			star.set_vein_mask();
			if((star.vein_mask & sc.need_veins) != sc.need_veins)
				return false;
		}
		if(sc.need_base) {
			star.ensure_bases();
			if(star.base_num < sc.min_base_num || star.base_num > sc.max_base_num)
				return false;
		}
		if(!check_star_planets(star,sc,manager,check_planet_level<Level>))
			return false;
	}
	if constexpr(Level == 3)
		return !sc.need_veins || check_star_upper_veins(star,sc);
	if constexpr(Level == 4)
		return !sc.need_veins || check_star_real_veins(star,sc);
	return true;
}

template<class Check>
static bool check_planet_count(GalaxyClassSimple& galaxy,int need,Check check) {
	if(need <= 0)
		return true;
	galaxy.ensure_planet_count();
	int left = galaxy.planet_count;
	for(StarClassSimple& star : galaxy.stars) {
		if(need <= 0)
			return true;
		if(left < need)
			return false;
		star.ensure_planets();
		for(PlanetClassSimple& planet : star.planets) {
			if(need <= 0)
				return true;
			if(left < need)
				return false;
			left--;
			if(check(planet))
				need--;
		}
	}
	return need <= 0;
}

static int endpoint_capacity(const ConditionManager& manager,ConditionRef ref) {
	if(ref.type == ConditionType::Star)
		return manager.stars[ref.index].satisfy_num;
	if(ref.type == ConditionType::Planet)
		return manager.planets[ref.index].satisfy_num;
	throw std::invalid_argument("绑定端点必须为恒星或行星条件");
}

template<class CheckPlanet,class CheckStar>
static void bond_positions(GalaxyClassSimple& galaxy,
	ConditionRef condition,CheckPlanet check_planet,CheckStar check_star,const ConditionManager& manager,std::vector<VectorLF3>& result) {
	result.clear();
	if(condition.type == ConditionType::Planet) {
		const PlanetCondition& pc = manager.planets[condition.index];
		for(StarClassSimple& star : galaxy.stars) {
			star.ensure_planets();
			for(PlanetClassSimple& planet : star.planets)
				if(check_planet(planet,pc,manager)) result.push_back(star.position);
		}
	} else {
		const StarCondition& sc = manager.stars[condition.index];
		for(StarClassSimple& star : candidate_range(std::span<StarClassSimple>(galaxy.stars),sc.start_index,sc.end_index))
			if(check_star(star,sc,manager)) result.push_back(star.position);
	}
}

template<class CheckPlanet,class CheckStar>
static bool check_bond(WorkSpace& workspace,const BondCondition& condition,CheckPlanet check_planet,CheckStar check_star,const ConditionManager& manager) {
	if(condition.satisfy_num <= 0)
		return true;
	const int limit1 = endpoint_capacity(manager,condition.con1);
	const int limit2 = endpoint_capacity(manager,condition.con2);
	if(limit1 <= 0 || limit2 <= 0)
		return false;
	GalaxyClassSimple& galaxy = workspace.galaxy;
	galaxy.ensure_star_position();
	std::vector<VectorLF3>& pos1 = workspace.bond_positions1;
	std::vector<VectorLF3>& pos2 = workspace.bond_positions2;
	bond_positions(galaxy,condition.con1,check_planet,check_star,manager,pos1);
	if(pos1.size()*limit1 < condition.satisfy_num)
		return false;
	bond_positions(galaxy,condition.con2,check_planet,check_star,manager,pos2);
	if(pos2.size()*limit2 < condition.satisfy_num)
		return false;
	const int n1 = static_cast<int>(pos1.size());
	const int n2 = static_cast<int>(pos2.size());
	const int sink = n1+n2+1;
	MaxFlowGraph& graph = workspace.bond_graph;
	graph.reset(sink+1);
	for(int i=0;i<n1;++i) graph.add_edge(0,i+1,limit1);
	for(int j=0;j<n2;++j) graph.add_edge(n1+j+1,sink,limit2);
	for(int i=0;i<n1;++i)
		for(int j=0;j<n2;++j)
			if((pos1[i]-pos2[j]).magnitude() <= condition.distance)
				graph.add_edge(i+1,n1+j+1);
	return graph.flow(0,sink,condition.satisfy_num);
}

static uint16_t galaxy_missing_upper(const GalaxyClassSimple& galaxy,const GalaxyMineralCondition& condition) {
	return missing_veins(condition,galaxy.upper_veins_point,galaxy.upper_veins_amount);
}

static uint16_t galaxy_missing_real(const GalaxyClassSimple& galaxy,const GalaxyMineralCondition& condition) {
	return missing_veins(condition,galaxy.real_veins_point,galaxy.real_veins_amount);
}

static bool check_galaxy_upper_vein(WorkSpace& workspace,const GalaxyMineralCondition& condition) {
	GalaxyClassSimple& galaxy = workspace.galaxy;
	uint16_t missing = galaxy_missing_upper(galaxy,condition);
	if(!missing)
		return true;
	for(StarClassSimple& star : galaxy.stars) {
		star.ensure_planets();
		for(PlanetClassSimple& planet : star.planets) {
			planet.ensure_theme();
			if(planet.vein_mask & missing) {
				if(planet.ensure_upper_veins(condition.need_veins_amount)) {
					missing = galaxy_missing_upper(galaxy,condition);
					if(!missing)
						return true;
				}
			}
		}
	}
	return false;
}

static void prepare_galaxy_vein_candidates(GalaxyClassSimple& galaxy,const GalaxyMineralCondition& condition,std::array<int,14>& remaining_cost,std::vector<int>& candidates) {
	candidates.clear();
	candidates.reserve(16);
	for(StarClassSimple& star : galaxy.stars) {
		star.ensure_planets();
		for(PlanetClassSimple& planet : star.planets) {
			planet.ensure_theme();
			if(!(planet.vein_mask & condition.need_veins))
				continue;
			planet.ensure_upper_veins(condition.need_veins_amount);
			if(!(planet.state & EPlanetState::RealVein) && (planet.vein_mask & condition.need_veins)) {
				candidates.push_back(static_cast<int>(&planet-galaxy.planets.data()));
				for(int i=0;i<14;++i)
					if(planet.vein_mask & (1<<i))
						++remaining_cost[i];
			}
		}
	}
}

// 调用前已确认 R < D <= U；评分只影响顺序，边界判定始终使用整数。
static int select_galaxy_vein_constraint(const GalaxyClassSimple& galaxy,const GalaxyMineralCondition& condition,const std::array<int,14>& remaining_cost,bool& selected_amount) {
	int selected_id = -1;
	selected_amount = false;
	double best_score = std::numeric_limits<double>::infinity();
	for(int i=0;i<14;++i) {
		if(!(condition.need_veins & (1<<i)))
			continue;
		for(int amount=0;amount<2;++amount) {
			if(amount && !condition.need_veins_amount)
				continue;
			uint64_t demand = amount ? condition.veins_amount[i] : condition.veins_point[i];
			uint64_t real = amount ? galaxy.real_veins_amount[i] : galaxy.real_veins_point[i];
			uint64_t upper = amount ? galaxy.upper_veins_amount[i] : galaxy.upper_veins_point[i];
			if(real >= demand)
				continue;
			const double ratio = static_cast<double>(demand-real) / static_cast<double>(upper-real);
			// 经验概率仅决定顺序；严格超过比例与整数满足需求的边界差异不参与判定。
			const double probability = get_vein_exceed_probability(static_cast<EVeinType>(i+1),amount ? VeinMetric::Amount : VeinMetric::Point,ratio);
			const double score = probability < 1.0 ? static_cast<double>(remaining_cost[i])/(1.0-probability) : std::numeric_limits<double>::infinity();
			if(score < best_score) {
				best_score = score;
				selected_id = i;
				selected_amount = amount != 0;
			}
		}
	}
	// 全部概率为 1 时兜底选择最低成本；倒序遍历使成本相同时优先最大矿种编号。
	if(selected_id < 0) {
		int best_cost = std::numeric_limits<int>::max();
		for(int i=13;i>=0;--i) {
			if(!(condition.need_veins & (1<<i)) || remaining_cost[i] >= best_cost)
				continue;
			const bool missing_points = galaxy.real_veins_point[i] < condition.veins_point[i];
			const bool missing_amounts = condition.need_veins_amount && galaxy.real_veins_amount[i] < condition.veins_amount[i];
			if(!missing_points && !missing_amounts)
				continue;
			best_cost = remaining_cost[i];
			selected_id = i;
			selected_amount = !missing_points;
		}
	}
	return selected_id;
}

static bool check_galaxy_real_vein(WorkSpace& workspace,const GalaxyMineralCondition& condition) {
	GalaxyClassSimple& galaxy = workspace.galaxy;
	if(!galaxy_missing_real(galaxy,condition))
		return true;
	// 三级的汇总可能不完整，仅在当前四级条件确实需要时补齐相关上界。
	std::array<int,14> remaining_cost{};
	std::vector<int>& candidates = workspace.vein_candidates;
	prepare_galaxy_vein_candidates(galaxy,condition,remaining_cost,candidates);
	while(true) {
		if(!galaxy_missing_real(galaxy,condition))
			return true;
		if(galaxy_missing_upper(galaxy,condition))
			return false;
		bool amount = false;
		int mineral = select_galaxy_vein_constraint(galaxy,condition,remaining_cost,amount);
		int selected = -1;
		uint64_t best_contribution = 0;
		for(int i=0;i<static_cast<int>(candidates.size());++i) {
			const PlanetClassSimple& planet = galaxy.planets[candidates[i]];
			uint64_t contribution = amount ? planet.veins_amount[mineral] : planet.veins_point[mineral];
			if(contribution > best_contribution) {
				best_contribution = contribution;
				selected = i;
			}
		}
		if(selected < 0)
			return !galaxy_missing_real(galaxy,condition);
		// 一颗星球生成全部矿种，接口同步全部汇总，下一轮重新选择约束。
		PlanetClassSimple& planet = galaxy.planets[candidates[selected]];
		// 真实生成会改写掩码，先扣除该候选对所有矿种的剩余检查成本。
		for(int i=0;i<14;++i)
			if(planet.vein_mask & (1<<i))
				--remaining_cost[i];
		planet.ensure_real_veins();
		// 保序移除已生成行星，同贡献时继续沿用原恒星/行星顺序。
		candidates.erase(candidates.begin()+selected);
	}
}

using CheckStar = bool (*)(StarClassSimple&,const StarCondition&,const ConditionManager&);
using CheckPlanet = bool (*)(PlanetClassSimple&,const PlanetCondition&,const ConditionManager&);
using CheckMineral = bool (*)(WorkSpace&,const GalaxyMineralCondition&);

struct Stage {
	CheckStar star;
	CheckPlanet planet;
	CheckMineral mineral;
};

// 恒星和行星检查按级别实例化，调度表保留每级可调用的检查。
static const Stage stages[] = {
	{check_star_level<1>,nullptr,nullptr},
	{check_star_level<2>,check_planet_level<2>,nullptr},
	{check_star_level<3>,check_planet_level<3>,check_galaxy_upper_vein},
	{check_star_level<4>,check_planet_level<4>,check_galaxy_real_vein}
};

static EnumResult check_core(WorkSpace& workspace,const ConditionManager& manager,ConditionRef ref,int level,bool quick) {
	GalaxyClassSimple& galaxy = workspace.galaxy;
	const Stage& stage = stages[level-1];
	bool passed = false;
	int complete_level = 1;
	switch(ref.type) {
	case ConditionType::GalaxyMineral: {
		const GalaxyMineralCondition& condition = manager.galaxy_minerals[ref.index];
		if(!condition.need_veins)
			return EnumResult::True;
		if(!stage.mineral)
			return EnumResult::Unknown;
		passed = stage.mineral(workspace,condition);
		complete_level = 3;
		break;
	}
	case ConditionType::Star: {
		const StarCondition& condition = manager.stars[ref.index];
		const std::span<StarClassSimple> candidates = candidate_range(std::span<StarClassSimple>(galaxy.stars),condition.start_index,condition.end_index);
		passed = check_count(candidates,condition.satisfy_num,[&](StarClassSimple& star) {
			return stage.star(star,condition,manager);
		});
		complete_level = condition.level;
		break;
	}
	case ConditionType::Planet: {
		const PlanetCondition& condition = manager.planets[ref.index];
		if(!stage.planet)
			return EnumResult::Unknown;
		passed = check_planet_count(galaxy,condition.satisfy_num,[&](PlanetClassSimple& planet) {
			return stage.planet(planet,condition,manager);
		});
		complete_level = condition.level;
		break;
	}
	case ConditionType::Bond: {
		const BondCondition& condition = manager.bonds[ref.index];
		if(!stage.planet)
			return EnumResult::Unknown;
		passed = check_bond(workspace,condition,stage.planet,stage.star,manager);
		complete_level = condition.level;
		break;
	}
	default: throw std::invalid_argument("不支持的核心条件类型");
	}
	if(!passed)
		return EnumResult::False;
	// 上界通过不能证明真实资源满足，尤其不能被 NOT 当作完整真值。
	if(complete_level == 3 && !quick)
		complete_level = 4;
	return level >= complete_level ? EnumResult::True : EnumResult::Unknown;
}

bool check_seed(const SeedStruct& seed,const ConditionManager& conditions,bool quick) {
	WorkSpace workspace;
	return check_seed(seed,conditions,quick,workspace);
}

bool check_seed(const SeedStruct& seed,const ConditionManager& conditions,bool quick,WorkSpace& workspace) {
	return check_seed(seed,conditions,quick,workspace,0);
}

bool check_seed(const SeedStruct& seed,const ConditionManager& conditions,bool quick,WorkSpace& workspace,std::size_t start_index) {
	workspace.results.reset(conditions.core_conditions.size());
	workspace.bond_positions1.clear();
	workspace.bond_positions2.clear();
	workspace.vein_candidates.clear();
	workspace.galaxy.init(seed);
	ResultManager& results = workspace.results;
	for(int level=1;level<=(quick ? 3 : 4);level++) {
		const std::size_t count = conditions.core_conditions.size();
		for(std::size_t i=0;i<count;i++) {
			const ConditionRef& ref = conditions.core_conditions[(start_index+i) % count];
			const EnumResult root = conditions.evaluate_root(results);
			if(root != EnumResult::Unknown)
				return root == EnumResult::True;
			EnumResult& result = results.results[ref.result_index];
			if(result != EnumResult::Unknown)
				continue;
			result = check_core(workspace,conditions,ref,level,quick);
		}
		const EnumResult root = conditions.evaluate_root(results);
		if(root != EnumResult::Unknown)
			return root == EnumResult::True;
	}
	throw std::logic_error("最终检查后仍有未知条件，请检查条件级别与引用");
}
