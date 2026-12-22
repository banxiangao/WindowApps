/* Smallest entry point for one GoogleTest test: nothing but the framework. */
#include <gmock/gmock.h>
int main(int argc, char **argv)
{
    testing::InitGoogleMock(&argc, argv);
    return RUN_ALL_TESTS();
}
