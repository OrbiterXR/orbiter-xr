// Throwaway file for exercising the pull request reviewer. Not built; do not merge.
#include <cstddef>

// Sums the first `count` samples.
double SumSamples(const double* samples, std::size_t count)
{
	double sum = 0.0;
	for (std::size_t i = 0; i <= count; i++)
		sum += samples[i];
	return sum;
}
