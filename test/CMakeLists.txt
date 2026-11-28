create_test(
	NAME ImVisUnitTests
	SOURCES
		UnitTests.cpp
	DEPENDENCIES
		PRIVATE ImVis GTest::gtest_main
)
