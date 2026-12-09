#pragma once

#include <cstddef>
#include <cstdint>
#include <immintrin.h>

#include "DotNet35Random.hpp"

// The game Mono evaluates each double operation separately. In particular,
// neither contraction nor reassociation is valid for this deterministic noise.
#ifdef _MSC_VER
#pragma float_control(precise,on,push)
#pragma fp_contract(off)
#endif

#ifdef __AVX2__
class SimplexNoise
{
public:
	int perm[512] = {0};
	int permMod12[512] = {0};
protected:
	static constexpr double F3 = 1.0 / 3.0;
	static constexpr double G3 = 1.0 / 6.0;

public:
	void Init(int seed) {
		short p[256] = {0};
		for(int i = 0; i < 256; i++)
		{
			p[i] = (short)i;
		}
		DotNet35Random dotNet35Random = DotNet35Random(seed);
		for(int j = 0; j < 256; j++)
		{
			int num = dotNet35Random.Next(0,256);
			int num2 = p[j];
			p[j] = p[num];
			p[num] = (short)num2;
		}
		for(int k = 0; k < 256; k++)
		{
			const int value = p[k];
			const int gradient_index = value % 12;
			perm[k] = value;
			perm[k + 256] = value;
			permMod12[k] = gradient_index;
			permMod12[k + 256] = gradient_index;
		}
	};

protected:
	static int fastfloor(double x) {
		return (int)std::floor(x);
	}

	struct GradientBytes {
		__m128i x,y,z;
	};

	static __forceinline GradientBytes lookup_gradients(__m128i indices) {
		// 每个字节存一个梯度编号，三次重排同时查出最多十六个角点的系数。
		return {
			_mm_shuffle_epi8(_mm_setr_epi8(1,-1,1,-1,1,-1,1,-1,0,0,0,0,0,0,0,0),indices),
			_mm_shuffle_epi8(_mm_setr_epi8(1,1,-1,-1,0,0,0,0,1,-1,1,-1,0,0,0,0),indices),
			_mm_shuffle_epi8(_mm_setr_epi8(0,0,0,0,1,1,-1,-1,1,1,-1,-1,0,0,0,0),indices)
		};
	}

	template<int offset>
	static __forceinline __m256d Contribution(__m256d x,__m256d y,__m256d z,GradientBytes gradients) {
		// C#: ((0.6 - x*x) - y*y) - z*z, with rounding after each operation.
		__m256d attenuation = _mm256_sub_pd(_mm256_set1_pd(0.6),_mm256_mul_pd(x,x));
		attenuation = _mm256_sub_pd(attenuation,_mm256_mul_pd(y,y));
		attenuation = _mm256_sub_pd(attenuation,_mm256_mul_pd(z,z));
		const __m256d inactive = _mm256_cmp_pd(attenuation,_mm256_setzero_pd(),_CMP_LT_OQ);

		const __m256d gx = _mm256_cvtepi32_pd(_mm_cvtepi8_epi32(_mm_srli_si128(gradients.x,offset)));
		const __m256d gy = _mm256_cvtepi32_pd(_mm_cvtepi8_epi32(_mm_srli_si128(gradients.y,offset)));
		const __m256d gz = _mm256_cvtepi32_pd(_mm_cvtepi8_epi32(_mm_srli_si128(gradients.z,offset)));
		const __m256d dot = _mm256_add_pd(_mm256_add_pd(_mm256_mul_pd(gx,x),_mm256_mul_pd(gy,y)),_mm256_mul_pd(gz,z));

		attenuation = _mm256_mul_pd(attenuation,attenuation);
		attenuation = _mm256_mul_pd(attenuation,attenuation);
		// C# returns literal +0 for inactive corners, irrespective of dot's sign.
		return _mm256_andnot_pd(inactive,_mm256_mul_pd(attenuation,dot));
	}

	static __forceinline __m256d Contribution(__m256d x,__m256d y,__m256d z,__m128i indices) {
		const __m128i packed = _mm_shuffle_epi8(indices,_mm_setr_epi8(0,4,8,12,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1));
		return Contribution<0>(x,y,z,lookup_gradients(packed));
	}

public:
	SimplexNoise() {};

	SimplexNoise(int seed) {
		Init(seed);
	};

	double Noise(double x,double y,double z) const
	{
		double skew = (x + y + z) * F3;
		int i = fastfloor(x + skew);
		int j = fastfloor(y + skew);
		int k = fastfloor(z + skew);

		double unskew = (double)(i + j + k) * G3;
		double x0 = x - ((double)i - unskew);
		double y0 = y - ((double)j - unskew);
		double z0 = z - ((double)k - unskew);

		// Three comparisons retain the C# branch tree's tie ordering.
		const bool xy = x0 >= y0,xz = x0 >= z0,yz = y0 >= z0;
		int i1 = xy & xz;
		int j1 = !xy & yz;
		int k1 = 1 - i1 - j1;
		int i2 = xy | xz;
		int j2 = !xy | yz;
		int k2 = 2 - i2 - j2;

		int ii = i & 0xFF;
		int jj = j & 0xFF;
		int kk = k & 0xFF;

		// 四个角的 z 偏移只有 0 和 1，共用首级查表结果。
		const int zHash[2] = {perm[kk],perm[kk + 1]};
		const int hash0 = perm[jj + zHash[0]];
		const int hash1 = perm[jj + j1 + zHash[k1]];
		const int hash2 = perm[jj + j2 + zHash[k2]];
		const int hash3 = perm[jj + 1 + zHash[1]];

		__m128i gradientIndices32 = _mm_setr_epi32(
			permMod12[ii + hash0],
			permMod12[ii + i1 + hash1],
			permMod12[ii + i2 + hash2],
			permMod12[ii + 1 + hash3]);

		__m128i iOffsets = _mm_setr_epi32(0,i1,i2,1);
		__m128i jOffsets = _mm_setr_epi32(0,j1,j2,1);
		__m128i kOffsets = _mm_setr_epi32(0,k1,k2,1);
		__m256d cornerUnskew = _mm256_setr_pd(0.0,G3,2.0 * G3,3.0 * G3);

		__m256d x_ = _mm256_add_pd(
			_mm256_sub_pd(_mm256_set1_pd(x0),_mm256_cvtepi32_pd(iOffsets)),
			cornerUnskew);
		__m256d y_ = _mm256_add_pd(
			_mm256_sub_pd(_mm256_set1_pd(y0),_mm256_cvtepi32_pd(jOffsets)),
			cornerUnskew);
		__m256d z_ = _mm256_add_pd(
			_mm256_sub_pd(_mm256_set1_pd(z0),_mm256_cvtepi32_pd(kOffsets)),
			cornerUnskew);

		// Corner zero uses x0/y0/z0 directly, including their zero sign.
		x_ = _mm256_blend_pd(x_,_mm256_set1_pd(x0),1);
		y_ = _mm256_blend_pd(y_,_mm256_set1_pd(y0),1);
		z_ = _mm256_blend_pd(z_,_mm256_set1_pd(z0),1);
		__m256d result = Contribution(x_,y_,z_,gradientIndices32);

		// Keep the same left-to-right reduction order as the scalar version.
		__m128d result01 = _mm256_castpd256_pd128(result);
		__m128d result1 = _mm_unpackhi_pd(result01,result01);
		__m128d total = _mm_add_sd(result01,result1);
		__m128d result23 = _mm256_extractf128_pd(result,1);
		total = _mm_add_sd(total,result23);
		__m128d result3 = _mm_unpackhi_pd(result23,result23);
		total = _mm_add_sd(total,result3);

		return 32.696434 * _mm_cvtsd_f64(total);
	}

	double Noise3DFBM(double x,double y,double z,int nOctaves,double deltaAmp = 0.5,double deltaWLen = 2.0,double initialAmp = 0.5) const {
		double total = 0.0;
		int octave = 0;

		while(octave < nOctaves)
		{
			int remaining = nOctaves - octave;
			if(remaining == 1)
			{
				total += Noise(x,y,z) * initialAmp;
				break;
			}

			if(remaining == 2) {
				__m128d values = Noise_batch2(
					_mm_setr_pd(x,x * deltaWLen),
					_mm_setr_pd(y,y * deltaWLen),
					_mm_setr_pd(z,z * deltaWLen));
				values = _mm_mul_pd(values,_mm_setr_pd(initialAmp,initialAmp * deltaAmp));
				total += _mm_cvtsd_f64(values);
				total += _mm_cvtsd_f64(_mm_unpackhi_pd(values,values));
				break;
			}

			// Generate lanes sequentially to match the scalar frequency progression.
			double x1 = x * deltaWLen;
			double y1 = y * deltaWLen;
			double z1 = z * deltaWLen;
			double x2 = x1 * deltaWLen;
			double y2 = y1 * deltaWLen;
			double z2 = z1 * deltaWLen;
			double x3 = x2 * deltaWLen;
			double y3 = y2 * deltaWLen;
			double z3 = z2 * deltaWLen;

			__m256d values = Noise_batch4(
				_mm256_setr_pd(x,x1,x2,x3),
				_mm256_setr_pd(y,y1,y2,y3),
				_mm256_setr_pd(z,z1,z2,z3));

			double amplitude1 = initialAmp * deltaAmp;
			double amplitude2 = amplitude1 * deltaAmp;
			double amplitude3 = amplitude2 * deltaAmp;
			values = _mm256_mul_pd(values,_mm256_setr_pd(
				initialAmp,amplitude1,amplitude2,amplitude3));

			double octaveValues[4];
			_mm256_storeu_pd(octaveValues,values);
			int laneCount = (remaining < 4) ? remaining : 4;
			total += octaveValues[0];
			total += octaveValues[1];
			if(laneCount >= 3)
				total += octaveValues[2];
			if(laneCount == 4)
				total += octaveValues[3];

			if(laneCount < 4)
				break;

			x = x3 * deltaWLen;
			y = y3 * deltaWLen;
			z = z3 * deltaWLen;
			initialAmp = amplitude3 * deltaAmp;
			octave += 4;
		}

		return total;
	}

	double RidgedNoise(double x,double y,double z,int nOctaves,double deltaAmp = 0.5,double deltaWLen = 2.0,double initialAmp = 0.5) const {
		double total = 0.0;
		int octave = 0;

		while(octave < nOctaves)
		{
			int remaining = nOctaves - octave;
			if(remaining == 1)
			{
				total += std::abs(Noise(x,y,z) * initialAmp);
				break;
			}

			if(remaining == 2) {
				__m128d values = Noise_batch2(
					_mm_setr_pd(x,x * deltaWLen),
					_mm_setr_pd(y,y * deltaWLen),
					_mm_setr_pd(z,z * deltaWLen));
				values = _mm_mul_pd(values,_mm_setr_pd(initialAmp,initialAmp * deltaAmp));
				values = _mm_andnot_pd(_mm_set1_pd(-0.0),values);
				total += _mm_cvtsd_f64(values);
				total += _mm_cvtsd_f64(_mm_unpackhi_pd(values,values));
				break;
			}

			// Generate lanes sequentially to match the scalar frequency progression.
			double x1 = x * deltaWLen;
			double y1 = y * deltaWLen;
			double z1 = z * deltaWLen;
			double x2 = x1 * deltaWLen;
			double y2 = y1 * deltaWLen;
			double z2 = z1 * deltaWLen;
			double x3 = x2 * deltaWLen;
			double y3 = y2 * deltaWLen;
			double z3 = z2 * deltaWLen;

			__m256d values = Noise_batch4(
				_mm256_setr_pd(x,x1,x2,x3),
				_mm256_setr_pd(y,y1,y2,y3),
				_mm256_setr_pd(z,z1,z2,z3));

			double amplitude1 = initialAmp * deltaAmp;
			double amplitude2 = amplitude1 * deltaAmp;
			double amplitude3 = amplitude2 * deltaAmp;
			values = _mm256_mul_pd(values,_mm256_setr_pd(
				initialAmp,amplitude1,amplitude2,amplitude3));
			values = _mm256_andnot_pd(_mm256_set1_pd(-0.0),values);

			double octaveValues[4];
			_mm256_storeu_pd(octaveValues,values);
			int laneCount = (remaining < 4) ? remaining : 4;
			total += octaveValues[0];
			total += octaveValues[1];
			if(laneCount >= 3)
				total += octaveValues[2];
			if(laneCount == 4)
				total += octaveValues[3];

			if(laneCount < 4)
				break;

			x = x3 * deltaWLen;
			y = y3 * deltaWLen;
			z = z3 * deltaWLen;
			initialAmp = amplitude3 * deltaAmp;
			octave += 4;
		}

		return total;
	}

	__m128d __vectorcall Noise_batch2(const __m128d x,const __m128d y,const __m128d z) const {
		__m128d skew = _mm_mul_pd(_mm_add_pd(_mm_add_pd(x,y),z),_mm_set1_pd(F3));
		__m128d iFloor = _mm_floor_pd(_mm_add_pd(x,skew));
		__m128d jFloor = _mm_floor_pd(_mm_add_pd(y,skew));
		__m128d kFloor = _mm_floor_pd(_mm_add_pd(z,skew));
		__m128i i = _mm_cvttpd_epi32(iFloor);
		__m128i j = _mm_cvttpd_epi32(jFloor);
		__m128i k = _mm_cvttpd_epi32(kFloor);

		__m128i latticeSum = _mm_add_epi32(_mm_add_epi32(i,j),k);
		__m128d unskew = _mm_mul_pd(_mm_cvtepi32_pd(latticeSum),_mm_set1_pd(G3));
		__m128d x0 = _mm_sub_pd(x,_mm_sub_pd(_mm_cvtepi32_pd(i),unskew));
		__m128d y0 = _mm_sub_pd(y,_mm_sub_pd(_mm_cvtepi32_pd(j),unskew));
		__m128d z0 = _mm_sub_pd(z,_mm_sub_pd(_mm_cvtepi32_pd(k),unskew));

		__m128d xGeY = _mm_cmp_pd(x0,y0,_CMP_GE_OQ);
		__m128d xGeZ = _mm_cmp_pd(x0,z0,_CMP_GE_OQ);
		__m128d yGtX = _mm_cmp_pd(y0,x0,_CMP_GT_OQ);
		__m128d yGeZ = _mm_cmp_pd(y0,z0,_CMP_GE_OQ);
		__m128d one = _mm_set1_pd(1.0);
		__m128i i1 = _mm_cvttpd_epi32(_mm_and_pd(_mm_and_pd(xGeY,xGeZ),one));
		__m128i j1 = _mm_cvttpd_epi32(_mm_and_pd(_mm_and_pd(yGtX,yGeZ),one));
		__m128i i2 = _mm_cvttpd_epi32(_mm_and_pd(_mm_or_pd(xGeY,xGeZ),one));
		__m128i j2 = _mm_cvttpd_epi32(_mm_and_pd(_mm_or_pd(yGtX,yGeZ),one));
		__m128i oneInt = _mm_set1_epi32(1);
		__m128i k1 = _mm_sub_epi32(oneInt,_mm_add_epi32(i1,j1));
		__m128i k2 = _mm_sub_epi32(_mm_set1_epi32(2),_mm_add_epi32(i2,j2));

		__m128i mask255 = _mm_set1_epi32(0xFF);
		__m128i ii = _mm_and_si128(i,mask255);
		__m128i jj = _mm_and_si128(j,mask255);
		__m128i kk = _mm_and_si128(k,mask255);

		// Pack [point0/cornerA, point1/cornerA, point0/cornerB, point1/cornerB].
		// Every AVX2 lane is useful; the two independent hash chains cover all corners.
		const __m128i zero = _mm_setzero_si128();
		const __m128i iiPair = _mm_unpacklo_epi64(ii,ii);
		const __m128i jjPair = _mm_unpacklo_epi64(jj,jj);
		const __m128i i01 = _mm_unpacklo_epi64(zero,i1);
		const __m128i j01 = _mm_unpacklo_epi64(zero,j1);
		const __m128i k01 = _mm_unpacklo_epi64(zero,k1);
		const __m128i i23 = _mm_unpacklo_epi64(i2,oneInt);
		const __m128i j23 = _mm_unpacklo_epi64(j2,oneInt);
		const __m128i k23 = _mm_unpacklo_epi64(k2,oneInt);

		const __m128i kkNext = _mm_add_epi32(kk,oneInt);
		const __m128i zHash = _mm_i32gather_epi32(perm,_mm_unpacklo_epi64(kk,kkNext),4);
		const __m128i zHash0 = _mm_unpacklo_epi64(zHash,zHash);
		const __m128i zHash1 = _mm_unpackhi_epi64(zHash,zHash);
		__m128i hash01 = _mm_blendv_epi8(zHash0,zHash1,_mm_sub_epi32(zero,k01));
		__m128i hash23 = _mm_blendv_epi8(zHash0,zHash1,_mm_sub_epi32(zero,k23));
		hash01 = _mm_i32gather_epi32(perm,_mm_add_epi32(_mm_add_epi32(jjPair,j01),hash01),4);
		hash23 = _mm_i32gather_epi32(perm,_mm_add_epi32(_mm_add_epi32(jjPair,j23),hash23),4);
		const __m128i gradient01 = _mm_i32gather_epi32(permMod12,_mm_add_epi32(_mm_add_epi32(iiPair,i01),hash01),4);
		const __m128i gradient23 = _mm_i32gather_epi32(permMod12,_mm_add_epi32(_mm_add_epi32(iiPair,i23),hash23),4);

		const __m256d xx = _mm256_insertf128_pd(_mm256_castpd128_pd256(x0),x0,1);
		const __m256d yy = _mm256_insertf128_pd(_mm256_castpd128_pd256(y0),y0,1);
		const __m256d zz = _mm256_insertf128_pd(_mm256_castpd128_pd256(z0),z0,1);
		const __m256d unskew01 = _mm256_setr_pd(0.0,0.0,G3,G3);
		const __m256d unskew23 = _mm256_setr_pd(2.0 * G3,2.0 * G3,3.0 * G3,3.0 * G3);
		const __m128i pairs = _mm_packs_epi32(gradient01,gradient23);
		const GradientBytes gradients = lookup_gradients(_mm_packus_epi16(pairs,pairs));
		const __m256d result01 = Contribution<0>(
			_mm256_blend_pd(_mm256_add_pd(_mm256_sub_pd(xx,_mm256_cvtepi32_pd(i01)),unskew01),xx,3),
			_mm256_blend_pd(_mm256_add_pd(_mm256_sub_pd(yy,_mm256_cvtepi32_pd(j01)),unskew01),yy,3),
			_mm256_blend_pd(_mm256_add_pd(_mm256_sub_pd(zz,_mm256_cvtepi32_pd(k01)),unskew01),zz,3),gradients);
		const __m256d result23 = Contribution<4>(
			_mm256_add_pd(_mm256_sub_pd(xx,_mm256_cvtepi32_pd(i23)),unskew23),
			_mm256_add_pd(_mm256_sub_pd(yy,_mm256_cvtepi32_pd(j23)),unskew23),
			_mm256_add_pd(_mm256_sub_pd(zz,_mm256_cvtepi32_pd(k23)),unskew23),gradients);

		// Preserve ((corner0 + corner1) + corner2) + corner3 in each point's lane.
		__m128d total = _mm_add_pd(_mm256_castpd256_pd128(result01),_mm256_extractf128_pd(result01,1));
		total = _mm_add_pd(total,_mm256_castpd256_pd128(result23));
		total = _mm_add_pd(total,_mm256_extractf128_pd(result23,1));
		return _mm_mul_pd(total,_mm_set1_pd(32.696434));
	}

	__m128d __vectorcall Noise3DFBM_batch2(const __m128d x,const __m128d y,const __m128d z,int nOctaves,double deltaAmp = 0.5,double deltaWLen = 2.0,double initialAmp = 0.5) const {
		__m128d total = _mm_setzero_pd();
		const __m128d wavelengthStep = _mm_set1_pd(deltaWLen);
		__m128d fx = x,fy = y,fz = z;
		int octave = 0;
		// Four lanes evaluate two points at two consecutive octaves.
		// Advance frequencies/amplitudes one multiplication at a time to retain rounding.
		while(nOctaves - octave >= 2) {
			const __m128d x1 = _mm_mul_pd(fx,wavelengthStep);
			const __m128d y1 = _mm_mul_pd(fy,wavelengthStep);
			const __m128d z1 = _mm_mul_pd(fz,wavelengthStep);
			const double amplitude1 = initialAmp * deltaAmp;
			__m256d value = Noise_batch4(
				_mm256_insertf128_pd(_mm256_castpd128_pd256(fx),x1,1),
				_mm256_insertf128_pd(_mm256_castpd128_pd256(fy),y1,1),
				_mm256_insertf128_pd(_mm256_castpd128_pd256(fz),z1,1));
			value = _mm256_mul_pd(value,_mm256_setr_pd(initialAmp,initialAmp,amplitude1,amplitude1));
			total = _mm_add_pd(total,_mm256_castpd256_pd128(value));
			total = _mm_add_pd(total,_mm256_extractf128_pd(value,1));
			fx = _mm_mul_pd(x1,wavelengthStep);
			fy = _mm_mul_pd(y1,wavelengthStep);
			fz = _mm_mul_pd(z1,wavelengthStep);
			initialAmp = amplitude1 * deltaAmp;
			octave += 2;
		}
		if(octave < nOctaves) {
			__m128d value = _mm_mul_pd(Noise_batch2(fx,fy,fz),_mm_set1_pd(initialAmp));
			total = _mm_add_pd(total,value);
		}
		return total;
	}

	__m128d __vectorcall RidgedNoise_batch2(const __m128d x,const __m128d y,const __m128d z,int nOctaves,double deltaAmp = 0.5,double deltaWLen = 2.0,double initialAmp = 0.5) const {
		__m128d total = _mm_setzero_pd();
		const __m128d wavelengthStep = _mm_set1_pd(deltaWLen);
		__m128d fx = x,fy = y,fz = z;
		int octave = 0;
		// Four lanes evaluate two points at two consecutive octaves.
		// Advance frequencies/amplitudes one multiplication at a time to retain rounding.
		while(nOctaves - octave >= 2) {
			const __m128d x1 = _mm_mul_pd(fx,wavelengthStep);
			const __m128d y1 = _mm_mul_pd(fy,wavelengthStep);
			const __m128d z1 = _mm_mul_pd(fz,wavelengthStep);
			const double amplitude1 = initialAmp * deltaAmp;
			__m256d value = Noise_batch4(
				_mm256_insertf128_pd(_mm256_castpd128_pd256(fx),x1,1),
				_mm256_insertf128_pd(_mm256_castpd128_pd256(fy),y1,1),
				_mm256_insertf128_pd(_mm256_castpd128_pd256(fz),z1,1));
			value = _mm256_mul_pd(value,_mm256_setr_pd(initialAmp,initialAmp,amplitude1,amplitude1));
			value = _mm256_andnot_pd(_mm256_set1_pd(-0.0),value);
			total = _mm_add_pd(total,_mm256_castpd256_pd128(value));
			total = _mm_add_pd(total,_mm256_extractf128_pd(value,1));
			fx = _mm_mul_pd(x1,wavelengthStep);
			fy = _mm_mul_pd(y1,wavelengthStep);
			fz = _mm_mul_pd(z1,wavelengthStep);
			initialAmp = amplitude1 * deltaAmp;
			octave += 2;
		}
		if(octave < nOctaves) {
			__m128d value = _mm_mul_pd(Noise_batch2(fx,fy,fz),_mm_set1_pd(initialAmp));
			value = _mm_andnot_pd(_mm_set1_pd(-0.0),value);
			total = _mm_add_pd(total,value);
		}
		return total;
	}

	__m256d __vectorcall Noise_batch4(const __m256d x,const __m256d y,const __m256d z) const {
		__m256d skew = _mm256_mul_pd(_mm256_add_pd(_mm256_add_pd(x,y),z),_mm256_set1_pd(F3));
		__m256d iFloor = _mm256_floor_pd(_mm256_add_pd(x,skew));
		__m256d jFloor = _mm256_floor_pd(_mm256_add_pd(y,skew));
		__m256d kFloor = _mm256_floor_pd(_mm256_add_pd(z,skew));
		__m128i i = _mm256_cvttpd_epi32(iFloor);
		__m128i j = _mm256_cvttpd_epi32(jFloor);
		__m128i k = _mm256_cvttpd_epi32(kFloor);

		__m128i latticeSum = _mm_add_epi32(_mm_add_epi32(i,j),k);
		__m256d unskew = _mm256_mul_pd(_mm256_cvtepi32_pd(latticeSum),_mm256_set1_pd(G3));
		__m256d x0 = _mm256_sub_pd(x,_mm256_sub_pd(_mm256_cvtepi32_pd(i),unskew));
		__m256d y0 = _mm256_sub_pd(y,_mm256_sub_pd(_mm256_cvtepi32_pd(j),unskew));
		__m256d z0 = _mm256_sub_pd(z,_mm256_sub_pd(_mm256_cvtepi32_pd(k),unskew));

		__m256d xGeY = _mm256_cmp_pd(x0,y0,_CMP_GE_OQ);
		__m256d xGeZ = _mm256_cmp_pd(x0,z0,_CMP_GE_OQ);
		__m256d yGtX = _mm256_cmp_pd(y0,x0,_CMP_GT_OQ);
		__m256d yGeZ = _mm256_cmp_pd(y0,z0,_CMP_GE_OQ);
		__m256d one = _mm256_set1_pd(1.0);
		__m128i i1 = _mm256_cvttpd_epi32(_mm256_and_pd(_mm256_and_pd(xGeY,xGeZ),one));
		__m128i j1 = _mm256_cvttpd_epi32(_mm256_and_pd(_mm256_and_pd(yGtX,yGeZ),one));
		__m128i i2 = _mm256_cvttpd_epi32(_mm256_and_pd(_mm256_or_pd(xGeY,xGeZ),one));
		__m128i j2 = _mm256_cvttpd_epi32(_mm256_and_pd(_mm256_or_pd(yGtX,yGeZ),one));
		__m128i oneInt = _mm_set1_epi32(1);
		__m128i k1 = _mm_sub_epi32(oneInt,_mm_add_epi32(i1,j1));
		__m128i k2 = _mm_sub_epi32(_mm_set1_epi32(2),_mm_add_epi32(i2,j2));

		__m128i mask255 = _mm_set1_epi32(0xFF);
		__m128i ii = _mm_and_si128(i,mask255);
		__m128i jj = _mm_and_si128(j,mask255);
		__m128i kk = _mm_and_si128(k,mask255);

		// 只对 z 和 z + 1 分别取表一次，再按角的偏移选择。
		__m128i hash0 = _mm_i32gather_epi32(perm,kk,4);
		__m128i hash3 = _mm_i32gather_epi32(perm,_mm_add_epi32(kk,oneInt),4);
		const __m128i zero = _mm_setzero_si128();
		__m128i hash1 = _mm_blendv_epi8(hash0,hash3,_mm_sub_epi32(zero,k1));
		__m128i hash2 = _mm_blendv_epi8(hash0,hash3,_mm_sub_epi32(zero,k2));

		hash0 = _mm_i32gather_epi32(perm,_mm_add_epi32(jj,hash0),4);
		hash1 = _mm_i32gather_epi32(perm,_mm_add_epi32(_mm_add_epi32(jj,j1),hash1),4);
		hash2 = _mm_i32gather_epi32(perm,_mm_add_epi32(_mm_add_epi32(jj,j2),hash2),4);
		hash3 = _mm_i32gather_epi32(perm,_mm_add_epi32(_mm_add_epi32(jj,oneInt),hash3),4);

		__m128i gradient0 = _mm_i32gather_epi32(permMod12,_mm_add_epi32(ii,hash0),4);
		__m128i gradient1 = _mm_i32gather_epi32(permMod12,_mm_add_epi32(_mm_add_epi32(ii,i1),hash1),4);
		__m128i gradient2 = _mm_i32gather_epi32(permMod12,_mm_add_epi32(_mm_add_epi32(ii,i2),hash2),4);
		__m128i gradient3 = _mm_i32gather_epi32(permMod12,_mm_add_epi32(_mm_add_epi32(ii,oneInt),hash3),4);

		const __m128i packed = _mm_packus_epi16(_mm_packs_epi32(gradient0,gradient1),_mm_packs_epi32(gradient2,gradient3));
		const GradientBytes gradients = lookup_gradients(packed);
		__m256d result = Contribution<0>(x0,y0,z0,gradients);
		__m256d g1 = _mm256_set1_pd(G3);
		__m256d x1 = _mm256_add_pd(_mm256_sub_pd(x0,_mm256_cvtepi32_pd(i1)),g1);
		__m256d y1 = _mm256_add_pd(_mm256_sub_pd(y0,_mm256_cvtepi32_pd(j1)),g1);
		__m256d z1 = _mm256_add_pd(_mm256_sub_pd(z0,_mm256_cvtepi32_pd(k1)),g1);
		result = _mm256_add_pd(result,Contribution<4>(x1,y1,z1,gradients));

		__m256d g2 = _mm256_set1_pd(2.0 * G3);
		__m256d x2 = _mm256_add_pd(_mm256_sub_pd(x0,_mm256_cvtepi32_pd(i2)),g2);
		__m256d y2 = _mm256_add_pd(_mm256_sub_pd(y0,_mm256_cvtepi32_pd(j2)),g2);
		__m256d z2 = _mm256_add_pd(_mm256_sub_pd(z0,_mm256_cvtepi32_pd(k2)),g2);
		result = _mm256_add_pd(result,Contribution<8>(x2,y2,z2,gradients));

		__m256d half = _mm256_set1_pd(0.5);
		result = _mm256_add_pd(result,Contribution<12>(
			_mm256_add_pd(_mm256_sub_pd(x0,one),half),
			_mm256_add_pd(_mm256_sub_pd(y0,one),half),
			_mm256_add_pd(_mm256_sub_pd(z0,one),half),gradients));

		return _mm256_mul_pd(result,_mm256_set1_pd(32.696434));
	}

	void RidgedAndFBM3D(double x,double y,double z,int octaves,double frequency,
		double ridgeStep,double ridgeAmp,double fbmStep,double fbmAmp,double& ridge,double& fbm) const {
		ridge = fbm = 0.0;
		for(; octaves >= 2; octaves -= 2) {
			const double x1 = x * frequency,y1 = y * frequency,z1 = z * frequency;
			const __m128d samples = Noise_batch2(_mm_setr_pd(x,x1),_mm_setr_pd(y,y1),_mm_setr_pd(z,z1));
			double values[2];
			_mm_storeu_pd(values,samples);
			for(double value : values) {
				ridge += std::abs(value * ridgeAmp);
				fbm += value * fbmAmp;
				ridgeAmp *= ridgeStep;
				fbmAmp *= fbmStep;
			}
			x = x1 * frequency;
			y = y1 * frequency;
			z = z1 * frequency;
		}
		if(octaves == 1) {
			const double value = Noise(x,y,z);
			ridge += std::abs(value * ridgeAmp);
			fbm += value * fbmAmp;
		}
	}

	void __vectorcall RidgedAndFBM3D_batch2(__m128d x,__m128d y,__m128d z,int octaves,double frequency,
		double ridgeStep,double ridgeAmp,double fbmStep,double fbmAmp,__m128d& ridge,__m128d& fbm) const {
		ridge = fbm = _mm_setzero_pd();
		const __m128d frequencyStep = _mm_set1_pd(frequency);
		const __m256d sign = _mm256_set1_pd(-0.0);
		for(; octaves >= 2; octaves -= 2) {
			const __m128d x1 = _mm_mul_pd(x,frequencyStep);
			const __m128d y1 = _mm_mul_pd(y,frequencyStep);
			const __m128d z1 = _mm_mul_pd(z,frequencyStep);
			const __m256d samples = Noise_batch4(
				_mm256_insertf128_pd(_mm256_castpd128_pd256(x),x1,1),
				_mm256_insertf128_pd(_mm256_castpd128_pd256(y),y1,1),
				_mm256_insertf128_pd(_mm256_castpd128_pd256(z),z1,1));
			const double nextRidgeAmp = ridgeAmp * ridgeStep;
			const double nextFbmAmp = fbmAmp * fbmStep;
			const __m256d ridgeValues = _mm256_andnot_pd(sign,_mm256_mul_pd(samples,
				_mm256_setr_pd(ridgeAmp,ridgeAmp,nextRidgeAmp,nextRidgeAmp)));
			const __m256d fbmValues = _mm256_mul_pd(samples,_mm256_setr_pd(fbmAmp,fbmAmp,nextFbmAmp,nextFbmAmp));
			ridge = _mm_add_pd(ridge,_mm256_castpd256_pd128(ridgeValues));
			ridge = _mm_add_pd(ridge,_mm256_extractf128_pd(ridgeValues,1));
			fbm = _mm_add_pd(fbm,_mm256_castpd256_pd128(fbmValues));
			fbm = _mm_add_pd(fbm,_mm256_extractf128_pd(fbmValues,1));
			ridgeAmp = nextRidgeAmp * ridgeStep;
			fbmAmp = nextFbmAmp * fbmStep;
			x = _mm_mul_pd(x1,frequencyStep);
			y = _mm_mul_pd(y1,frequencyStep);
			z = _mm_mul_pd(z1,frequencyStep);
		}
		if(octaves == 1) {
			const __m128d sample = Noise_batch2(x,y,z);
			const __m128d ridgeValue = _mm_mul_pd(sample,_mm_set1_pd(ridgeAmp));
			ridge = _mm_add_pd(ridge,_mm_andnot_pd(_mm_set1_pd(-0.0),ridgeValue));
			fbm = _mm_add_pd(fbm,_mm_mul_pd(sample,_mm_set1_pd(fbmAmp)));
		}
	}

	void __vectorcall RidgedAndFBM3D_batch4(__m256d x,__m256d y,__m256d z,int octaves,double frequency,
		double ridgeStep,double ridgeAmp,double fbmStep,double fbmAmp,__m256d& ridge,__m256d& fbm) const {
		ridge = fbm = _mm256_setzero_pd();
		const __m256d frequencyStep = _mm256_set1_pd(frequency);
		const __m256d sign = _mm256_set1_pd(-0.0);
		for(int octave = 0; octave < octaves; ++octave) {
			const __m256d sample = Noise_batch4(x,y,z);
			const __m256d ridgeValue = _mm256_mul_pd(sample,_mm256_set1_pd(ridgeAmp));
			ridge = _mm256_add_pd(ridge,_mm256_andnot_pd(sign,ridgeValue));
			fbm = _mm256_add_pd(fbm,_mm256_mul_pd(sample,_mm256_set1_pd(fbmAmp)));
			ridgeAmp *= ridgeStep;
			fbmAmp *= fbmStep;
			x = _mm256_mul_pd(x,frequencyStep);
			y = _mm256_mul_pd(y,frequencyStep);
			z = _mm256_mul_pd(z,frequencyStep);
		}
	}

	__m256d __vectorcall Noise3DFBM_batch4(const __m256d x,const __m256d y,const __m256d z,int nOctaves,double deltaAmp = 0.5,double deltaWLen = 2.0,double initialAmp = 0.5) const {
		__m256d total = _mm256_setzero_pd();
		__m256d amplitude = _mm256_set1_pd(initialAmp);
		const __m256d amplitudeStep = _mm256_set1_pd(deltaAmp);
		const __m256d wavelengthStep = _mm256_set1_pd(deltaWLen);
		__m256d fx = x,fy = y,fz = z;
		for(int octave = 0; octave < nOctaves; ++octave) {
			__m256d value = _mm256_mul_pd(Noise_batch4(fx,fy,fz),amplitude);
			total = _mm256_add_pd(total,value);
			amplitude = _mm256_mul_pd(amplitude,amplitudeStep);
			fx = _mm256_mul_pd(fx,wavelengthStep);
			fy = _mm256_mul_pd(fy,wavelengthStep);
			fz = _mm256_mul_pd(fz,wavelengthStep);
		}
		return total;
	}

	__m256d __vectorcall RidgedNoise_batch4(const __m256d x,const __m256d y,const __m256d z,int nOctaves,double deltaAmp = 0.5,double deltaWLen = 2.0,double initialAmp = 0.5) const {
		__m256d total = _mm256_setzero_pd();
		__m256d amplitude = _mm256_set1_pd(initialAmp);
		const __m256d amplitudeStep = _mm256_set1_pd(deltaAmp);
		const __m256d wavelengthStep = _mm256_set1_pd(deltaWLen);
		const __m256d signMask = _mm256_set1_pd(-0.0);
		__m256d fx = x,fy = y,fz = z;
		for(int octave = 0; octave < nOctaves; ++octave) {
			__m256d value = _mm256_mul_pd(Noise_batch4(fx,fy,fz),amplitude);
			total = _mm256_add_pd(total,_mm256_andnot_pd(signMask,value));
			amplitude = _mm256_mul_pd(amplitude,amplitudeStep);
			fx = _mm256_mul_pd(fx,wavelengthStep);
			fy = _mm256_mul_pd(fy,wavelengthStep);
			fz = _mm256_mul_pd(fz,wavelengthStep);
		}
		return total;
	}
};
#else
class Grad
{
public:
	double x,y,z;
	constexpr Grad(double x,double y,double z): x(x),y(y),z(z) {}
};

class SimplexNoise
{
public:
	int perm[512] = {0};
	int permMod12[512] = {0};
protected:
	static constexpr double F3 = 1.0 / 3.0;
	static constexpr double G3 = 1.0 / 6.0;

	static constexpr Grad grad3[12] = {
		Grad(1,1,0),Grad(-1,1,0),Grad(1,-1,0),Grad(-1,-1,0),
		Grad(1,0,1),Grad(-1,0,1),Grad(1,0,-1),Grad(-1,0,-1),
		Grad(0,1,1),Grad(0,-1,1),Grad(0,1,-1),Grad(0,-1,-1)
	};

	inline double dot(const Grad& g,const double& x,const double& y,const double& z) const
	{
		return g.x * x + g.y * y + g.z * z;
	}

public:
	void Init(int seed) {
		short p[256] = {0};
		for(int i = 0; i < 256; i++)
		{
			p[i] = (short)i;
		}
		DotNet35Random dotNet35Random = DotNet35Random(seed);
		for(int j = 0; j < 256; j++)
		{
			int num = dotNet35Random.Next(0,256);
			int num2 = p[j];
			p[j] = p[num];
			p[num] = (short)num2;
		}
		for(int k = 0; k < 256; k++)
		{
			const int value = p[k];
			const int gradient_index = value % 12;
			perm[k] = value;
			perm[k + 256] = value;
			permMod12[k] = gradient_index;
			permMod12[k + 256] = gradient_index;
		}
	};

protected:
	static int fastfloor(double x) {
		return (int)std::floor(x);
	}

public:
	SimplexNoise() {};

	SimplexNoise(int seed) {
		Init(seed);
	};

	double Noise(double x,double y,double z) const {
		double num = (x + y + z) * F3;
		int num2 = fastfloor(x + num);
		int num3 = fastfloor(y + num);
		int num4 = fastfloor(z + num);
		double num5 = (double)(num2 + num3 + num4) * G3;
		double num6 = (double)num2 - num5;
		double num7 = (double)num3 - num5;
		double num8 = (double)num4 - num5;
		double num9 = x - num6;
		double num10 = y - num7;
		double num11 = z - num8;

		int num12,num13,num14,num15,num16,num17;
		if(num9 >= num10) {
			if(num10 >= num11) {
				num12 = 1; num13 = 0; num14 = 0; num15 = 1; num16 = 1; num17 = 0;
			} else if(num9 >= num11) {
				num12 = 1; num13 = 0; num14 = 0; num15 = 1; num16 = 0; num17 = 1;
			} else {
				num12 = 0; num13 = 0; num14 = 1; num15 = 1; num16 = 0; num17 = 1;
			}
		} else if(num10 < num11) {
			num12 = 0; num13 = 0; num14 = 1; num15 = 0; num16 = 1; num17 = 1;
		} else if(num9 < num11) {
			num12 = 0; num13 = 1; num14 = 0; num15 = 0; num16 = 1; num17 = 1;
		} else {
			num12 = 0; num13 = 1; num14 = 0; num15 = 1; num16 = 1; num17 = 0;
		}

		double num18 = num9 - (double)num12 + G3;
		double num19 = num10 - (double)num13 + G3;
		double num20 = num11 - (double)num14 + G3;
		double num21 = num9 - (double)num15 + 2.0 * G3;
		double num22 = num10 - (double)num16 + 2.0 * G3;
		double num23 = num11 - (double)num17 + 2.0 * G3;
		double num24 = num9 - 1.0 + 3.0 * G3;
		double num25 = num10 - 1.0 + 3.0 * G3;
		double num26 = num11 - 1.0 + 3.0 * G3;
		int num27 = num2 & 0xFF;
		int num28 = num3 & 0xFF;
		int num29 = num4 & 0xFF;
		const int zHash[2] = {perm[num29],perm[num29 + 1]};
		int num30 = permMod12[num27 + perm[num28 + zHash[0]]];
		int num31 = permMod12[num27 + num12 + perm[num28 + num13 + zHash[num14]]];
		int num32 = permMod12[num27 + num15 + perm[num28 + num16 + zHash[num17]]];
		int num33 = permMod12[num27 + 1 + perm[num28 + 1 + zHash[1]]];

		double num34 = 0.6 - num9 * num9 - num10 * num10 - num11 * num11;
		double num35;
		if(num34 < 0.0)
		{
			num35 = 0.0;
		} else
		{
			num34 *= num34;
			num35 = num34 * num34 * dot(grad3[num30],num9,num10,num11);
		}
		double num36 = 0.6 - num18 * num18 - num19 * num19 - num20 * num20;
		double num37;
		if(num36 < 0.0)
		{
			num37 = 0.0;
		} else
		{
			num36 *= num36;
			num37 = num36 * num36 * dot(grad3[num31],num18,num19,num20);
		}
		double num38 = 0.6 - num21 * num21 - num22 * num22 - num23 * num23;
		double num39;
		if(num38 < 0.0)
		{
			num39 = 0.0;
		} else
		{
			num38 *= num38;
			num39 = num38 * num38 * dot(grad3[num32],num21,num22,num23);
		}
		double num40 = 0.6 - num24 * num24 - num25 * num25 - num26 * num26;
		double num41;
		if(num40 < 0.0)
		{
			num41 = 0.0;
		} else
		{
			num40 *= num40;
			num41 = num40 * num40 * dot(grad3[num33],num24,num25,num26);
		}
		double total = num35 + num37 + num39 + num41;

		return 32.696434 * total;
	}

	double Noise3DFBM(double x,double y,double z,int nOctaves,double deltaAmp = 0.5,double deltaWLen = 2.0,double initialAmp = 0.5) const {
		double num = 0.0;
		double num2 = initialAmp;
		for(int i = 0; i < nOctaves; i++)
		{
			num += Noise(x,y,z) * num2;
			num2 *= deltaAmp;
			x *= deltaWLen;
			y *= deltaWLen;
			z *= deltaWLen;
		}
		return num;
	}

	double RidgedNoise(double x,double y,double z,int nOctaves,double deltaAmp = 0.5,double deltaWLen = 2.0,double initialAmp = 0.5) const {
		double num = 0.0;
		double num2 = initialAmp;
		for(int i = 0; i < nOctaves; i++)
		{
			num += std::abs(Noise(x,y,z) * num2);
			num2 *= deltaAmp;
			x *= deltaWLen;
			y *= deltaWLen;
			z *= deltaWLen;
		}
		return num;
	}

	void RidgedAndFBM3D(double x,double y,double z,int octaves,double frequency,
		double ridgeStep,double ridgeAmp,double fbmStep,double fbmAmp,double& ridge,double& fbm) const {
		ridge = fbm = 0.0;
		for(int octave = 0; octave < octaves; ++octave) {
			const double sample = Noise(x,y,z);
			ridge += std::abs(sample * ridgeAmp);
			fbm += sample * fbmAmp;
			ridgeAmp *= ridgeStep;
			fbmAmp *= fbmStep;
			x *= frequency;
			y *= frequency;
			z *= frequency;
		}
	}
};
#endif

#ifdef _MSC_VER
#pragma float_control(pop)
#endif
