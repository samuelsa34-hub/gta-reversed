#include "ConvoySecurityPolicy.h"
#include <iostream>
#include <limits>
#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while(false)
int main() {
    using namespace livingworld;
    static_assert(ClassifyEscort({true,true,0.f}) == EscortCondition::Close);
    static_assert(ClassifyEscort({true,true,5625.f}) == EscortCondition::Close);
    static_assert(ClassifyEscort({true,true,5625.1f}) == EscortCondition::Distant);
    static_assert(ClassifyEscort({true,true,62500.f}) == EscortCondition::Distant);
    static_assert(ClassifyEscort({true,true,62500.1f}) == EscortCondition::Missing);
    static_assert(ClassifyEscort({false,true,0.f}) == EscortCondition::Missing);
    static_assert(ClassifyEscort({true,false,0.f}) == EscortCondition::Missing);
    CHECK(ClassifyEscort({true,true,std::numeric_limits<float>::quiet_NaN()}) == EscortCondition::Missing);
    CHECK(ClassifyEscort({true,true,std::numeric_limits<float>::infinity()}) == EscortCondition::Missing);
    CHECK(!ConvoySecurityReport{}.HasCoverage());
    CHECK((ConvoySecurityReport{1,1,1,3}.HasCoverage()));
}
