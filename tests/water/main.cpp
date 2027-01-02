#include <gtest/gtest.h>
#include <tge/init/init.hpp>

// With the job system, as the waves ahead are a job's.
int main(int argc, char** argv)
{
	::testing::InitGoogleTest(&argc, argv);
	Tge::Initialize();
	int const result{ RUN_ALL_TESTS() };
	Tge::Terminate();

	return result;
}
