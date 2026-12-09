// Original 2022 Copyright https://github.com/crazyyao0.
#pragma once
#include <cmath>
#include <cstdint>
#include <climits>
#include <stdexcept>
#ifdef __AVX2__
#include <immintrin.h>
#endif

#ifdef __AVX2__
class DotNet35Random
{
	// 闭式系数及模式选择改编自 DSPSeedCalc/dspugen/util/dotnet35random.cc。
	// Copyright (c) 2022 Soar Qin<soarchin@gmail.com>, MIT License.
	// 系数组合了初始递推、四次预热和首次取数，下标 0 填零以对齐本地状态。
	alignas(32) static constexpr std::uint32_t kCtorA[56] = {
		0u, 1188866975u, 104619035u, 98506040u, 1930160261u, 460453760u, 553521130u, 63590247u,
		189300646u, 2096129061u, 874292181u, 54853122u, 1980180053u, 936932544u, 1872836162u, 1341373866u,
		1880796673u, 473778584u, 1191700092u, 618301335u, 2004849740u, 339991764u, 1745104951u, 2018659723u,
		1545732565u, 1475386933u, 602213603u, 1199248118u, 1468718941u, 1616370667u, 859742094u, 1139263613u,
		1921171685u, 66267226u, 504025477u, 220875322u, 1591607876u, 78102882u, 500258362u, 1616274511u,
		1465625193u, 1210379790u, 1429286003u, 34827042u, 1255212761u, 1240628129u, 1129614624u, 69397912u,
		1598352793u, 1106606583u, 2067773716u, 1943511657u, 526938082u, 1059763507u, 18725188u, 292892799u,
	};

	alignas(32) static constexpr std::uint32_t kCtorB[4][56] = {
	{
		0u, 1642498050u, 1133811092u, 893560685u, 904300578u, 297125879u, 1702316819u, 1776990684u,
		2108790567u, 1745207198u, 1046162790u, 1432102142u, 1221434926u, 886731239u, 683739305u, 420875050u,
		494680805u, 680303161u, 902402616u, 178858672u, 1524056686u, 150472389u, 707565357u, 1788348234u,
		1480605809u, 1844568867u, 1841298860u, 1029872642u, 425925259u, 1024745864u, 386575130u, 2092574539u,
		1693398327u, 1712034442u, 50447299u, 1163472598u, 1560973921u, 1878880130u, 1172661582u, 2101977896u,
		909631672u, 1903542908u, 1732192546u, 1122939914u, 648189864u, 1467323024u, 280686209u, 853356781u,
		1395464540u, 1645131905u, 1904093005u, 50667664u, 759676291u, 2073281792u, 2029883800u, 1018694416u,
	},
	{
		0u, 1642498050u, 1133811092u, 893560683u, 904300578u, 297125879u, 1702316819u, 1776990684u,
		2108790567u, 1745207198u, 1046162778u, 1432102142u, 1221434926u, 886731239u, 683739305u, 420875050u,
		494680805u, 680303141u, 902402616u, 178858672u, 1524056686u, 150472389u, 707565357u, 1788348234u,
		1480605801u, 1844568867u, 1841298860u, 1029872644u, 425925259u, 1024745864u, 386575130u, 2092574539u,
		1693398327u, 1712034442u, 50447313u, 1163472598u, 1560973921u, 1878880130u, 1172661582u, 2101977896u,
		909631672u, 1903542938u, 1732192546u, 1122939914u, 648189864u, 1467323024u, 280686209u, 853356781u,
		1395464560u, 1645131905u, 1904093005u, 50667662u, 759676291u, 2073281792u, 2029883800u, 1018694418u,
	},
	{
		0u, 1642498050u, 1133811092u, 893560671u, 904300578u, 297125879u, 1702316819u, 1776990684u,
		2108790567u, 1745207198u, 1046162760u, 1432102142u, 1221434926u, 886731239u, 683739305u, 420875050u,
		494680805u, 680303141u, 902402616u, 178858672u, 1524056688u, 150472389u, 707565357u, 1788348234u,
		1480605807u, 1844568867u, 1841298860u, 1029872658u, 425925259u, 1024745864u, 386575130u, 2092574539u,
		1693398327u, 1712034442u, 50447341u, 1163472598u, 1560973921u, 1878880130u, 1172661582u, 2101977896u,
		909631672u, 1903542948u, 1732192546u, 1122939914u, 648189862u, 1467323024u, 280686209u, 853356781u,
		1395464550u, 1645131905u, 1904093005u, 50667646u, 759676291u, 2073281792u, 2029883800u, 1018694416u,
	},
	{
		0u, 1642498050u, 1133811092u, 893560669u, 904300578u, 297125879u, 1702316819u, 1776990684u,
		2108790567u, 1745207198u, 1046162748u, 1432102142u, 1221434926u, 886731239u, 683739305u, 420875050u,
		494680805u, 680303121u, 902402616u, 178858672u, 1524056688u, 150472389u, 707565357u, 1788348234u,
		1480605799u, 1844568867u, 1841298860u, 1029872660u, 425925259u, 1024745864u, 386575130u, 2092574539u,
		1693398327u, 1712034442u, 50447355u, 1163472598u, 1560973921u, 1878880130u, 1172661582u, 2101977896u,
		909631672u, 1903542978u, 1732192546u, 1122939914u, 648189862u, 1467323024u, 280686209u, 853356781u,
		1395464570u, 1645131905u, 1904093005u, 50667644u, 759676291u, 2073281792u, 2029883800u, 1018694418u,
	},
	};


	static std::uint32_t reduce_product(std::uint64_t product) {
		const std::uint32_t folded = static_cast<std::uint32_t>((product & INT_MAX) + (product >> 31));
		return folded >= INT_MAX ? folded - INT_MAX : folded;
	}

public:
	int seedArray[56];
	int inext = 0;
	int inextp = 31;

	int cache_index = 1;

	DotNet35Random(int seed)
	{
		if(seed == INT_MIN)
			throw std::overflow_error("DotNet35Random: absolute seed exceeds Int32");
		const int num = 161803398 - std::abs(seed);
		std::uint32_t x = num;
		int mode = 0;
		if(num < 0) {
			x = static_cast<std::uint32_t>(num + INT_MAX);
			// 首轮两次可能回绕的减法决定常数项，临界值使用原递推。
			const std::uint32_t a23 = reduce_product(2147483626ull * x + 34);
			const std::uint32_t a30 = reduce_product(1150029940ull * x + 286696116);
			if(a23 - x <= 1u || a30 - x - 1u <= 1u) {
				initialize_exact(num);
				return;
			}
			mode = 2 * (a23 > x) + (a30 > x);
		}
		const __m256i factor = _mm256_set1_epi64x(x);
		const __m256i mask = _mm256_set1_epi64x(INT_MAX);
		const __m256i modulus = _mm256_set1_epi32(INT_MAX);
		for(int i = 0; i < 56; i += 8) {
			const __m256i a = _mm256_load_si256(reinterpret_cast<const __m256i*>(kCtorA + i));
			const __m256i b = _mm256_load_si256(reinterpret_cast<const __m256i*>(kCtorB[mode] + i));
			const __m256i even = _mm256_add_epi64(_mm256_mul_epu32(a, factor), _mm256_and_si256(b, mask));
			const __m256i odd = _mm256_add_epi64(_mm256_mul_epu32(_mm256_srli_epi64(a, 32), factor), _mm256_srli_epi64(b, 32));
			const __m256i even_fold = _mm256_add_epi64(_mm256_and_si256(even, mask), _mm256_srli_epi64(even, 31));
			const __m256i odd_fold = _mm256_add_epi64(_mm256_and_si256(odd, mask), _mm256_srli_epi64(odd, 31));
			const __m256i folded = _mm256_or_si256(even_fold, _mm256_slli_epi64(odd_fold, 32));
			const __m256i diff = _mm256_sub_epi32(folded, modulus);
			_mm256_storeu_si256(reinterpret_cast<__m256i*>(seedArray + i),
				_mm256_add_epi32(diff, _mm256_and_si256(_mm256_srai_epi32(diff, 31), modulus)));
		}
	}

private:
	void initialize_exact(int num)
	{
		seedArray[55] = num;
		int num2 = 1;
		int slot = 0;
		for(int i = 1; i < 55; i++)
		{
			slot += 21;
			if(slot >= 55)
				slot -= 55;
			seedArray[slot] = num2;
			int next_value = num - num2;
			if(next_value < 0)
				next_value += 2147483647;
			num = num2;
			num2 = next_value;
		}
		seedArray[0] = 0;

		__m256i const offset = _mm256_setr_epi32(7,0,1,2,3,4,5,6);
		__m256i r0 = _mm256_loadu_si256((__m256i*)seedArray);
		__m256i r1 = _mm256_loadu_si256((__m256i*)(seedArray + 8));
		__m256i r2 = _mm256_loadu_si256((__m256i*)(seedArray + 16));
		__m256i r3 = _mm256_loadu_si256((__m256i*)(seedArray + 24));
		__m256i r4 = _mm256_loadu_si256((__m256i*)(seedArray + 32));
		__m256i r5 = _mm256_loadu_si256((__m256i*)(seedArray + 40));
		__m256i r6 = _mm256_loadu_si256((__m256i*)(seedArray + 48));
		for(int j = 1; j < 6; j++)
		{
			__m256i r7 = _mm256_permutevar8x32_epi32(r4,offset);
			r0 = _mm256_sub_epi32(r0,r7);
			r7 = _mm256_srai_epi32(r0,31);
			r7 = _mm256_srli_epi32(r7,1);
			r0 = _mm256_add_epi32(r0,r7);

			r7 = _mm256_permutevar8x32_epi32(r5,offset);
			r7 = _mm256_insert_epi32(r7,_mm256_extract_epi32(r4,7),0);
			r1 = _mm256_sub_epi32(r1,r7);
			r7 = _mm256_srai_epi32(r1,31);
			r7 = _mm256_srli_epi32(r7,1);
			r1 = _mm256_add_epi32(r1,r7);

			r7 = _mm256_permutevar8x32_epi32(r6,offset);
			r7 = _mm256_insert_epi32(r7,_mm256_extract_epi32(r5,7),0);
			r2 = _mm256_sub_epi32(r2,r7);
			r7 = _mm256_srai_epi32(r2,31);
			r7 = _mm256_srli_epi32(r7,1);
			r2 = _mm256_add_epi32(r2,r7);

			r7 = _mm256_insert_epi32(r0,_mm256_extract_epi32(r6,7),0);
			r3 = _mm256_sub_epi32(r3,r7);
			r7 = _mm256_srai_epi32(r3,31);
			r7 = _mm256_srli_epi32(r7,1);
			r3 = _mm256_add_epi32(r3,r7);

			r4 = _mm256_sub_epi32(r4,r1);
			r7 = _mm256_srai_epi32(r4,31);
			r7 = _mm256_srli_epi32(r7,1);
			r4 = _mm256_add_epi32(r4,r7);

			r5 = _mm256_sub_epi32(r5,r2);
			r7 = _mm256_srai_epi32(r5,31);
			r7 = _mm256_srli_epi32(r7,1);
			r5 = _mm256_add_epi32(r5,r7);

			r6 = _mm256_sub_epi32(r6,r3);
			r7 = _mm256_srai_epi32(r6,31);
			r7 = _mm256_srli_epi32(r7,1);
			r6 = _mm256_add_epi32(r6,r7);
		}
		_mm256_storeu_si256((__m256i*)seedArray,r0);
		_mm256_storeu_si256((__m256i*)(seedArray + 8),r1);
		_mm256_storeu_si256((__m256i*)(seedArray + 16),r2);
		_mm256_storeu_si256((__m256i*)(seedArray + 24),r3);
		_mm256_storeu_si256((__m256i*)(seedArray + 32),r4);
		_mm256_storeu_si256((__m256i*)(seedArray + 40),r5);
		_mm256_storeu_si256((__m256i*)(seedArray + 48),r6);
	}

public:
	double NextDouble()
	{
		return Sample();
	}

	double Sample()
	{
		int num;
		if(cache_index < 56) {
			num = seedArray[cache_index++];
		} else {
			if(++inext >= 56)
				inext = 1;
			if(++inextp >= 56)
				inextp = 1;
			num = seedArray[inext] - seedArray[inextp];
			if(num < 0)
				num += 2147483647;
			seedArray[inext] = num;
		}
		return (double)num * 4.6566128752457969E-10;
	}

	int Next()
	{
		return (int)(Sample() * 2147483647.0);
	}

	int Next(int maxValue)
	{
		return (int)(Sample() * (double)maxValue);
	}

	int Next(int minValue,int maxValue)
	{
		unsigned int num = (unsigned int)(maxValue - minValue);
		if(num <= 1)
			return minValue;
		return (int)((unsigned int)(Sample() * (double)num) + minValue);
	}
};
#else
class DotNet35Random
{
public:
	int seedArray[56];
	int inext = 0;
	int inextp = 31;

	DotNet35Random(int seed)
	{
		int num = 161803398 - std::abs(seed);
		seedArray[55] = num;
		int num2 = 1;
		int slot = 0;
		for(int i = 1; i < 55; i++)
		{
			slot += 21;
			if(slot >= 55)
				slot -= 55;
			seedArray[slot] = num2;
			int next_value = num - num2;
			if(next_value < 0)
				next_value += 2147483647;
			num = num2;
			num2 = next_value;
		}

		for(int j = 1; j < 5; j++)
		{
			for(int k = 1; k < 56; k++)
			{
				seedArray[k] -= seedArray[1 + (k + 30) % 55];
				if(seedArray[k] < 0)
				{
					seedArray[k] += 2147483647;
				}
			}
		}
	}

	double NextDouble()
	{
		return Sample();
	}

	double Sample()
	{
		if(++inext >= 56)
			inext = 1;
		if(++inextp >= 56)
			inextp = 1;
		int num = seedArray[inext] - seedArray[inextp];
		if(num < 0)
			num += 2147483647;
		seedArray[inext] = num;
		return (double)num * 4.6566128752457969E-10;
	}

	int Next()
	{
		return (int)(Sample() * 2147483647.0);
	}

	int Next(int maxValue)
	{
		return (int)(Sample() * (double)maxValue);
	}

	int Next(int minValue,int maxValue)
	{
		unsigned int num = (unsigned int)(maxValue - minValue);
		if(num <= 1)
			return minValue;
		return (int)((unsigned int)(Sample() * (double)num) + minValue);
	}
};
#endif

#ifdef __AVX2__
class DotNet35RandomLong
{
public:
	int seedArray[56];

	static constexpr int CACHESCALE = 16;
	static constexpr int CACHESIZE = 55 * CACHESCALE;
	int cache[CACHESIZE];
	int cache_index = CACHESIZE;

	DotNet35RandomLong(int seed)
	{
		int num = 161803398 - std::abs(seed);
		seedArray[55] = num;
		int num2 = 1;
		int slot = 0;
		for(int i = 1; i < 55; i++)
		{
			slot += 21;
			if(slot >= 55)
				slot -= 55;
			seedArray[slot] = num2;
			int next_value = num - num2;
			if(next_value < 0)
				next_value += 2147483647;
			num = num2;
			num2 = next_value;
		}
		seedArray[0] = 0;

		__m256i const offset = _mm256_setr_epi32(7,0,1,2,3,4,5,6);
		__m256i r0 = _mm256_loadu_si256((__m256i*)seedArray);
		__m256i r1 = _mm256_loadu_si256((__m256i*)(seedArray + 8));
		__m256i r2 = _mm256_loadu_si256((__m256i*)(seedArray + 16));
		__m256i r3 = _mm256_loadu_si256((__m256i*)(seedArray + 24));
		__m256i r4 = _mm256_loadu_si256((__m256i*)(seedArray + 32));
		__m256i r5 = _mm256_loadu_si256((__m256i*)(seedArray + 40));
		__m256i r6 = _mm256_loadu_si256((__m256i*)(seedArray + 48));
		for(int j = 1; j < 5; j++)
		{
			__m256i r7 = _mm256_permutevar8x32_epi32(r4,offset);
			r0 = _mm256_sub_epi32(r0,r7);
			r7 = _mm256_srai_epi32(r0,31);
			r7 = _mm256_srli_epi32(r7,1);
			r0 = _mm256_add_epi32(r0,r7);

			r7 = _mm256_permutevar8x32_epi32(r5,offset);
			r7 = _mm256_insert_epi32(r7,_mm256_extract_epi32(r4,7),0);
			r1 = _mm256_sub_epi32(r1,r7);
			r7 = _mm256_srai_epi32(r1,31);
			r7 = _mm256_srli_epi32(r7,1);
			r1 = _mm256_add_epi32(r1,r7);

			r7 = _mm256_permutevar8x32_epi32(r6,offset);
			r7 = _mm256_insert_epi32(r7,_mm256_extract_epi32(r5,7),0);
			r2 = _mm256_sub_epi32(r2,r7);
			r7 = _mm256_srai_epi32(r2,31);
			r7 = _mm256_srli_epi32(r7,1);
			r2 = _mm256_add_epi32(r2,r7);

			r7 = _mm256_insert_epi32(r0,_mm256_extract_epi32(r6,7),0);
			r3 = _mm256_sub_epi32(r3,r7);
			r7 = _mm256_srai_epi32(r3,31);
			r7 = _mm256_srli_epi32(r7,1);
			r3 = _mm256_add_epi32(r3,r7);

			r4 = _mm256_sub_epi32(r4,r1);
			r7 = _mm256_srai_epi32(r4,31);
			r7 = _mm256_srli_epi32(r7,1);
			r4 = _mm256_add_epi32(r4,r7);

			r5 = _mm256_sub_epi32(r5,r2);
			r7 = _mm256_srai_epi32(r5,31);
			r7 = _mm256_srli_epi32(r7,1);
			r5 = _mm256_add_epi32(r5,r7);

			r6 = _mm256_sub_epi32(r6,r3);
			r7 = _mm256_srai_epi32(r6,31);
			r7 = _mm256_srli_epi32(r7,1);
			r6 = _mm256_add_epi32(r6,r7);
		}
		_mm256_storeu_si256((__m256i*)seedArray,r0);
		_mm256_storeu_si256((__m256i*)(seedArray + 8),r1);
		_mm256_storeu_si256((__m256i*)(seedArray + 16),r2);
		_mm256_storeu_si256((__m256i*)(seedArray + 24),r3);
		_mm256_storeu_si256((__m256i*)(seedArray + 32),r4);
		_mm256_storeu_si256((__m256i*)(seedArray + 40),r5);
		_mm256_storeu_si256((__m256i*)(seedArray + 48),r6);
	}

	void fill_cache() {
		__m256i const offset = _mm256_setr_epi32(7,0,1,2,3,4,5,6);
		__m256i const drop0 = _mm256_setr_epi32(1,2,3,4,5,6,7,0);
		__m256i r0 = _mm256_loadu_si256((__m256i*)seedArray);
		__m256i r1 = _mm256_loadu_si256((__m256i*)(seedArray + 8));
		__m256i r2 = _mm256_loadu_si256((__m256i*)(seedArray + 16));
		__m256i r3 = _mm256_loadu_si256((__m256i*)(seedArray + 24));
		__m256i r4 = _mm256_loadu_si256((__m256i*)(seedArray + 32));
		__m256i r5 = _mm256_loadu_si256((__m256i*)(seedArray + 40));
		__m256i r6 = _mm256_loadu_si256((__m256i*)(seedArray + 48));
		for(int i = 0;i < CACHESCALE;i++) {
			__m256i r7 = _mm256_permutevar8x32_epi32(r4,offset);
			r0 = _mm256_sub_epi32(r0,r7);
			r7 = _mm256_srai_epi32(r0,31);
			r7 = _mm256_srli_epi32(r7,1);
			r0 = _mm256_add_epi32(r0,r7);

			r7 = _mm256_permutevar8x32_epi32(r5,offset);
			r7 = _mm256_insert_epi32(r7,_mm256_extract_epi32(r4,7),0);
			r1 = _mm256_sub_epi32(r1,r7);
			r7 = _mm256_srai_epi32(r1,31);
			r7 = _mm256_srli_epi32(r7,1);
			r1 = _mm256_add_epi32(r1,r7);

			r7 = _mm256_permutevar8x32_epi32(r6,offset);
			r7 = _mm256_insert_epi32(r7,_mm256_extract_epi32(r5,7),0);
			r2 = _mm256_sub_epi32(r2,r7);
			r7 = _mm256_srai_epi32(r2,31);
			r7 = _mm256_srli_epi32(r7,1);
			r2 = _mm256_add_epi32(r2,r7);

			r7 = _mm256_insert_epi32(r0,_mm256_extract_epi32(r6,7),0);
			r3 = _mm256_sub_epi32(r3,r7);
			r7 = _mm256_srai_epi32(r3,31);
			r7 = _mm256_srli_epi32(r7,1);
			r3 = _mm256_add_epi32(r3,r7);

			r4 = _mm256_sub_epi32(r4,r1);
			r7 = _mm256_srai_epi32(r4,31);
			r7 = _mm256_srli_epi32(r7,1);
			r4 = _mm256_add_epi32(r4,r7);

			r5 = _mm256_sub_epi32(r5,r2);
			r7 = _mm256_srai_epi32(r5,31);
			r7 = _mm256_srli_epi32(r7,1);
			r5 = _mm256_add_epi32(r5,r7);

			r6 = _mm256_sub_epi32(r6,r3);
			r7 = _mm256_srai_epi32(r6,31);
			r7 = _mm256_srli_epi32(r7,1);
			r6 = _mm256_add_epi32(r6,r7);

			int* start_ptr = cache + i * 55;
			_mm256_storeu_si256((__m256i*)start_ptr,_mm256_permutevar8x32_epi32(r0,drop0));
			_mm256_storeu_si256((__m256i*)(start_ptr + 7),r1);
			_mm256_storeu_si256((__m256i*)(start_ptr + 15),r2);
			_mm256_storeu_si256((__m256i*)(start_ptr + 23),r3);
			_mm256_storeu_si256((__m256i*)(start_ptr + 31),r4);
			_mm256_storeu_si256((__m256i*)(start_ptr + 39),r5);
			_mm256_storeu_si256((__m256i*)(start_ptr + 47),r6);
		}
		_mm256_storeu_si256((__m256i*)seedArray,r0);
		_mm256_storeu_si256((__m256i*)(seedArray + 8),r1);
		_mm256_storeu_si256((__m256i*)(seedArray + 16),r2);
		_mm256_storeu_si256((__m256i*)(seedArray + 24),r3);
		_mm256_storeu_si256((__m256i*)(seedArray + 32),r4);
		_mm256_storeu_si256((__m256i*)(seedArray + 40),r5);
		_mm256_storeu_si256((__m256i*)(seedArray + 48),r6);
	}

	double NextDouble()
	{
		return Sample();
	}

	double Sample()
	{
		if(cache_index >= CACHESIZE) {
			fill_cache();
			cache_index = 0;
		}
		int num = cache[cache_index++];
		return (double)num * 4.6566128752457969E-10;
	}

	int Next()
	{
		return (int)(Sample() * 2147483647.0);
	}

	int Next(int maxValue)
	{
		return (int)(Sample() * (double)maxValue);
	}

	int Next(int minValue,int maxValue)
	{
		unsigned int num = (unsigned int)(maxValue - minValue);
		if(num <= 1)
			return minValue;
		return (int)((unsigned int)(Sample() * (double)num) + minValue);
	}
};
#else
using DotNet35RandomLong = DotNet35Random;
#endif
