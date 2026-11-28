#pragma once
#include <thread>
#include <stop_token>
#include <atomic>
#include <chrono>
#include <ctime>
#include <iterator>
#include <vector>

#include "defines.hpp"
#include "get_galaxy_data.hpp"
#include "src/DotNet35Random.hpp"

class GPUBenchmark {
protected:
	std::vector<std::jthread> threads{};
	bool stopped = false;
	bool started = false;
	std::atomic<int> num = 0;

	std::chrono::steady_clock::time_point tag;

	int max_thread;

	void main_func(std::stop_token stop_token, int seed) {
		DotNet35Random rand_gen = DotNet35Random(seed);
		while(!stop_token.stop_requested()) {
			const SeedStruct input{
				rand_gen.Next(0,100000000),
				static_cast<uint8_t>(rand_gen.Next(32,65)),
				static_cast<uint8_t>(rand_gen.Next(0,static_cast<int>(std::size(resource_rates)))),
				rand_gen.Next(0,2) != 0,
				static_cast<uint8_t>(rand_gen.Next(0,static_cast<int>(std::size(dark_fog_initial_colonize_rates)))),
				static_cast<uint8_t>(rand_gen.Next(0,static_cast<int>(std::size(dark_fog_max_density_rates)))),
				static_cast<uint8_t>(rand_gen.Next(0,static_cast<int>(std::size(dark_fog_initial_growth_rates)))),
				static_cast<uint8_t>(rand_gen.Next(0,static_cast<int>(std::size(dark_fog_growth_speed_factors))))
			};
			const GalaxyData galaxy = get_galaxy_data(input,false);
			int planet_num = 0;
			for(const StarData& star: galaxy.stars)
				for(const PlanetData& planet: star.planets)
					if(!planet.is_gas)
						planet_num++;
			num.fetch_add(planet_num);
		}
	}
public:
	explicit GPUBenchmark(int max_thread): max_thread(max_thread) {}

	~GPUBenchmark() {
		shutdown();
	}

	void run() {
		if(started || stopped)
			return;
		started = true;

		int seed = static_cast<int>(std::time(nullptr));
		DotNet35Random rand_gen = DotNet35Random(seed);
		for(int i=0;i<max_thread;i++) {
			threads.emplace_back([this](std::stop_token stop_token, int worker_seed) {
				main_func(stop_token, worker_seed);
			}, rand_gen.Next());
		}
	}

	void shutdown() {
		stopped = true;
		for(std::jthread& worker : threads)
			worker.request_stop();
		threads.clear();
	}

	void reset() {
		tag = std::chrono::steady_clock::now();
		num.store(0);
	}

	double get_speed() {
		auto now = std::chrono::steady_clock::now();
		double cur_num = (double)num.load();
		double use_time = (double)std::chrono::duration_cast<std::chrono::microseconds>(now-tag).count();
		double speed = 1000000 * cur_num / use_time;
		return speed;
	}
};
