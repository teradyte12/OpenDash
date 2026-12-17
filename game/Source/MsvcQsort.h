#pragma once

#include <cstddef>
#include <utility>
#include <vector>

// The ordering of the Windows C runtime's qsort (GD sorts with it): median-of-three quicksort on an explicit stack,
// partitions of 8 or fewer by selection of the largest. Not stable: equal elements land where this algorithm puts
// them. comp(a, b) returns <0, 0 or >0 like a qsort comparator.
template <class T, class Comp>
void msvcQsort(std::vector<T>& v, Comp comp)
{
	const std::ptrdiff_t num = (std::ptrdiff_t)v.size();
	if (num < 2) return;
	auto cmp = [&](std::ptrdiff_t a, std::ptrdiff_t b) { return comp(v[a], v[b]); };
	auto swp = [&](std::ptrdiff_t a, std::ptrdiff_t b) { if (a != b) std::swap(v[a], v[b]); };

	std::ptrdiff_t loStack[8 * sizeof(void*) - 2], hiStack[8 * sizeof(void*) - 2];
	int sp = 0;
	std::ptrdiff_t lo = 0, hi = num - 1;
	for (;;)
	{
		const std::ptrdiff_t size = hi - lo + 1;
		if (size <= 8)
		{
			for (std::ptrdiff_t h = hi; h > lo; --h)
			{
				std::ptrdiff_t max = lo;
				for (std::ptrdiff_t p = lo + 1; p <= h; ++p)
					if (cmp(p, max) > 0) max = p;
				swp(max, h);
			}
		}
		else
		{
			std::ptrdiff_t mid = lo + size / 2;
			if (cmp(lo, mid) > 0) swp(lo, mid);
			if (cmp(lo, hi) > 0) swp(lo, hi);
			if (cmp(mid, hi) > 0) swp(mid, hi);

			std::ptrdiff_t loGuy = lo, hiGuy = hi;
			for (;;)
			{
				if (mid > loGuy)
					do ++loGuy; while (loGuy < mid && cmp(loGuy, mid) <= 0);
				if (mid <= loGuy)
					do ++loGuy; while (loGuy <= hi && cmp(loGuy, mid) <= 0);
				do --hiGuy; while (hiGuy > mid && cmp(hiGuy, mid) > 0);
				if (hiGuy < loGuy) break;
				swp(loGuy, hiGuy);
				if (mid == hiGuy) mid = loGuy;
			}
			++hiGuy;
			if (mid < hiGuy)
				do --hiGuy; while (hiGuy > mid && cmp(hiGuy, mid) == 0);
			if (mid >= hiGuy)
				do --hiGuy; while (hiGuy > lo && cmp(hiGuy, mid) == 0);

			if (hiGuy - lo >= hi - loGuy)
			{
				if (lo < hiGuy) { loStack[sp] = lo; hiStack[sp] = hiGuy; ++sp; }
				if (loGuy < hi) { lo = loGuy; continue; }
			}
			else
			{
				if (loGuy < hi) { loStack[sp] = loGuy; hiStack[sp] = hi; ++sp; }
				if (lo < hiGuy) { hi = hiGuy; continue; }
			}
		}
		if (--sp < 0) return;
		lo = loStack[sp];
		hi = hiStack[sp];
	}
}
