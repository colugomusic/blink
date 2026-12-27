#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include <blink/host-impl.hpp>

TEST_CASE("no test") {
	auto host = blink::Host{};
	blink::init(&host);
	auto env_amp = blink::add::env::amp(&host);
	auto env_pitch = blink::add::env::pitch(&host);
	auto sld_speed = blink::add::slider::speed(&host);
}
