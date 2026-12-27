#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include <algorithm>
#include <blink/transform/stretch.hpp>
#include <blink/transform/tape.hpp>
#include <blink/varying.hpp>
#include <cmath>
#include <vector>

namespace {

constexpr auto PARAM = blink_ParamIdx{3};

auto make_value(float v, blink_VaryingValueMode mode = blink_VaryingValueMode_Offset, blink_ParamIdx param = PARAM) -> blink_VaryingValue {
	return {param, mode, v};
}

template <typename Params>
auto send(Params* params, std::vector<blink_VaryingValue> values) -> void {
	params->update({values.size(), values.data()});
}

auto last(const blink::varying::Real* x) -> float { return x->values[kFloatsPerDSPVector - 1]; }

struct env {
	std::vector<blink_RealPoint> points;
	blink_UniformEnvData data = {};
	env(std::vector<blink_RealPoint> points_, float min, float max, float default_value) : points{std::move(points_)} {
		data.points.count  = points.size();
		data.points.data   = points.data();
		data.points.min    = min;
		data.points.max    = max;
		data.default_value = default_value;
	}
};

struct reverse_points {
	std::vector<blink_IntPoint> points;
	blink_UniformOptionData data = {};
	reverse_points(std::vector<blink_IntPoint> points_) : points{std::move(points_)} {
		data.points.count  = points.size();
		data.points.data   = points.data();
		data.points.min    = -1;
		data.points.max    = 2;
		data.default_value = -1;
	}
};

// Plays a block from the given position, and gives back the sample position of every
// frame. get_varying(vector) gives the value to send for each vector.
struct player {
	blink::BlockPositions block_positions;
	blink::varying::Params<1> params;
	std::vector<double> out;
	std::vector<double> block;
	double pos = 0.0;
	auto play(auto* transform, auto config, int vectors, auto get_varying) -> void {
		for (int v = 0; v < vectors; v++) {
			auto positions = std::array<blink_Position, kFloatsPerDSPVector>{};
			for (auto& p : positions) { p = pos++; }
			block_positions.add(positions.data(), kFloatsPerDSPVector);
			send(&params, get_varying(v));
			const auto varying = params.find(PARAM);
			process(transform, config, varying);
			for (int i = 0; i < kFloatsPerDSPVector; i++) {
				out.push_back(transform->get_reversed_positions().positions[i]);
				block.push_back(positions[i]);
			}
		}
	}
private:
	auto process(blink::transform::Tape* x, blink::transform::Tape::Config config, const blink::varying::Real* varying) -> void {
		config.varying_pitch = varying;
		x->xform(config, block_positions, kFloatsPerDSPVector);
	}
	auto process(blink::transform::Stretch* x, blink::transform::Stretch::Config config, const blink::varying::Real* varying) -> void {
		config.varying_speed = varying;
		(*x)(config, block_positions, kFloatsPerDSPVector);
	}
};

auto constant(float v, blink_VaryingValueMode mode = blink_VaryingValueMode_Offset) {
	return [v, mode](int) { return std::vector{make_value(v, mode)}; };
}

auto nothing(int) -> std::vector<blink_VaryingValue> { return {}; }

auto make_tape_config() -> blink::transform::Tape::Config {
	auto out = blink::transform::Tape::Config{};
	out.unit_state_id = 1;
	return out;
}

auto play_tape(const blink::transform::Tape::Config& config, int vectors, auto get_varying, double beg = 0.0) -> std::vector<double> {
	auto tape = blink::transform::Tape{};
	auto p    = player{};
	p.pos = beg;
	p.play(&tape, config, vectors, get_varying);
	return p.out;
}

auto max_difference(const std::vector<double>& a, const std::vector<double>& b, size_t from = 0) -> double {
	REQUIRE(a.size() == b.size());
	auto out = 0.0;
	for (size_t i = from; i < a.size(); i++) { out = std::max(out, std::abs(a[i] - b[i])); }
	return out;
}

} // namespace

TEST_CASE("the count and the values don't share memory") {
	const auto value = make_value(1.0f);
	auto data = blink_VaryingParamData{};
	data.count  = 1;
	data.values = &value;
	CHECK(data.count == 1);
	CHECK(data.values == &value);
}

TEST_CASE("there is no varying value until one is received") {
	auto params = blink::varying::Params<2>{};
	send(&params, {});
	CHECK(params.find(PARAM) == nullptr);
	send(&params, {make_value(1.0f)});
	CHECK(params.find(PARAM) != nullptr);
	CHECK(params.find({4}) == nullptr);
	params.reset();
	CHECK(params.find(PARAM) == nullptr);
}

TEST_CASE("the first value is immediate, and the rest are smoothed") {
	auto params = blink::varying::Params<1>{};
	send(&params, {make_value(0.5f)});
	CHECK(params.find(PARAM)->values[0] == 0.5f);
	CHECK(last(params.find(PARAM)) == 0.5f);
	send(&params, {make_value(1.0f)});
	CHECK(params.find(PARAM)->values[0] > 0.5f);
	CHECK(params.find(PARAM)->values[0] < 0.55f);
	CHECK(last(params.find(PARAM)) == doctest::Approx(1.0f));
	SUBCASE("the value is kept until there's another one") {
		send(&params, {});
		send(&params, {});
		CHECK(params.find(PARAM)->values[0] == 1.0f);
		CHECK(last(params.find(PARAM)) == 1.0f);
	}
	SUBCASE("it's immediate again after a reset") {
		params.reset();
		send(&params, {make_value(-3.0f)});
		CHECK(params.find(PARAM)->values[0] == -3.0f);
	}
	SUBCASE("it's immediate if the mode changes") {
		send(&params, {make_value(7.0f, blink_VaryingValueMode_Override)});
		CHECK(params.find(PARAM)->values[0] == 7.0f);
	}
}

TEST_CASE("combining varying values with uniform values") {
	using namespace blink::varying;
	auto params = Params<1>{};
	CHECK(apply(params.find(PARAM), 0.5f) == 0.5f);
	CHECK(apply(params.find(PARAM), 5.0f, {0.0f, 1.0f}) == 5.0f);
	send(&params, {make_value(2.0f)});
	CHECK(apply(params.find(PARAM), 0.5f) == 2.5f);
	CHECK(apply(params.find(PARAM), 0.5f, Multiply{}) == 1.0f);
	CHECK(apply(params.find(PARAM), 0.5f, {0.0f, 2.0f}) == 2.0f);
	CHECK(apply(params.find(PARAM), ml::DSPVector(0.5f))[9] == 2.5f);
	CHECK(apply(params.find(PARAM), ml::DSPVector(0.5f), {0.0f, 2.0f})[9] == 2.0f);
	send(&params, {make_value(3.0f, blink_VaryingValueMode_Override)});
	CHECK(apply(params.find(PARAM), 0.5f) == 3.0f);
	CHECK(apply(params.find(PARAM), ml::DSPVector(0.5f), Multiply{})[9] == 3.0f);
}

TEST_CASE("a constant varying pitch is the same as transposing") {
	auto config = make_tape_config();
	SUBCASE("without an envelope") {
		const auto e = env{{}, -60.0f, 60.0f, 0.0f};
		config.env.pitch = &e.data;
		auto transposed  = config;
		transposed.transpose = 7.0f;
		CHECK(max_difference(play_tape(config, 100, constant(7.0f)), play_tape(transposed, 100, nothing)) < 0.01);
	}
	SUBCASE("with an envelope") {
		const auto e = env{{{500.0, -5.0f}, {3000.0, 12.0f}}, -60.0f, 60.0f, 0.0f};
		config.env.pitch = &e.data;
		auto transposed  = config;
		transposed.transpose = -7.0f;
		CHECK(max_difference(play_tape(config, 100, constant(-7.0f)), play_tape(transposed, 100, nothing)) < 0.01);
	}
	SUBCASE("with reverse points") {
		const auto e = env{{}, -60.0f, 60.0f, 0.0f};
		const auto r = reverse_points{{{1000.0, 1}, {2000.0, -1}, {3000.0, 0}, {4500.0, -1}}};
		config.env.pitch      = &e.data;
		config.option.reverse = &r.data;
		auto transposed = config;
		transposed.transpose = 5.0f;
		CHECK(max_difference(play_tape(config, 100, constant(5.0f)), play_tape(transposed, 100, nothing)) < 0.05);
	}
	SUBCASE("with warp points") {
		const auto e  = env{{}, -60.0f, 60.0f, 0.0f};
		auto points   = std::vector<blink_WarpPoint>{{0, 0, 0.0f}, {2000, 1000, 0.0f}, {3000, 4000, 0.0f}};
		auto warp     = blink_WarpPoints{points.size(), points.data()};
		config.env.pitch   = &e.data;
		config.warp_points = &warp;
		auto transposed = config;
		transposed.transpose = 5.0f;
		CHECK(max_difference(play_tape(config, 100, constant(5.0f)), play_tape(transposed, 100, nothing)) < 0.05);
	}
}

TEST_CASE("changing the varying pitch never makes the position jump") {
	const auto e = env{{}, -60.0f, 60.0f, 0.0f};
	auto config  = make_tape_config();
	config.env.pitch = &e.data;
	const auto wobble = [](int v) { return std::vector{make_value(12.0f * std::sin(float(v) * 0.7f))}; };
	const auto out    = play_tape(config, 200, wobble);
	for (size_t i = 1; i < out.size(); i++) {
		const auto step = out[i] - out[i - 1];
		REQUIRE(step > 0.49);
		REQUIRE(step < 2.01);
	}
}

TEST_CASE("starting in the middle of a sample") {
	const auto e = env{{}, -60.0f, 60.0f, 0.0f};
	auto config  = make_tape_config();
	config.env.pitch = &e.data;
	SUBCASE("every pitch starts from the same place") {
		// The block starts 1000 frames into its data, and the note starts at frame 10.
		config.data_offset = -1000;
		const auto out = play_tape(config, 10, constant(12.0f), 990.0);
		CHECK(out[10] == doctest::Approx(1000.0));
		CHECK(out[11] == doctest::Approx(1002.0));
		CHECK(out[9] == doctest::Approx(998.0));
	}
	SUBCASE("the gap before the sample is scaled") {
		config.data_offset = 500;
		const auto out = play_tape(config, 10, constant(12.0f), -500.0);
		CHECK(out[0] == doctest::Approx(-1000.0));
		CHECK(out[500] == doctest::Approx(0.0));
	}
}

TEST_CASE("playing again starts from the beginning") {
	const auto e = env{{}, -60.0f, 60.0f, 0.0f};
	auto config  = make_tape_config();
	config.env.pitch = &e.data;
	auto tape = blink::transform::Tape{};
	auto p    = player{};
	p.play(&tape, config, 10, constant(12.0f));
	p.pos = 0.0;
	SUBCASE("without a reset") {
		p.play(&tape, config, 1, constant(12.0f));
		CHECK(p.out[640] == doctest::Approx(0.0));
		CHECK(p.out[641] == doctest::Approx(2.0));
	}
	SUBCASE("with a reset, and no varying data") {
		tape.reset();
		p.params.reset();
		p.play(&tape, config, 1, nothing);
		CHECK(p.out[640] == doctest::Approx(0.0));
		CHECK(p.out[641] == doctest::Approx(1.0));
	}
}

TEST_CASE("overriding the pitch") {
	const auto e = env{{{0.0, -12.0f}, {5000.0, 12.0f}}, -60.0f, 60.0f, 0.0f};
	auto config  = make_tape_config();
	config.env.pitch = &e.data;
	config.outputs.derivatives.pitch = true;
	const auto out = play_tape(config, 50, constant(12.0f, blink_VaryingValueMode_Override));
	CHECK(out[0] == doctest::Approx(0.0));
	CHECK(out[3000] == doctest::Approx(6000.0));
}

TEST_CASE("nothing changes if there is no varying data") {
	const auto e = env{{{500.0, -5.0f}, {3000.0, 12.0f}}, -60.0f, 60.0f, 0.0f};
	const auto r = reverse_points{{{1000.0, 1}, {2000.0, -1}}};
	auto config  = make_tape_config();
	config.env.pitch      = &e.data;
	config.option.reverse = &r.data;
	const auto out = play_tape(config, 60, nothing);
	// Turning the unit on halfway through with a neutral value shouldn't be noticeable.
	const auto late = play_tape(config, 60, [](int v) { return v < 25 ? std::vector<blink_VaryingValue>{} : std::vector{make_value(0.0f)}; });
	CHECK(max_difference(out, late) < 0.01);
}

TEST_CASE("a reverse point is reached at the right time when the pitch is changing") {
	const auto e = env{{}, -60.0f, 60.0f, 0.0f};
	const auto r = reverse_points{{{2000.0, 1}, {4000.0, -1}}};
	auto config  = make_tape_config();
	config.env.pitch      = &e.data;
	config.option.reverse = &r.data;
	const auto out = play_tape(config, 80, [](int v) { return std::vector{make_value(12.0f * std::sin(float(v) * 0.3f))}; });
	CHECK(out[1999] > out[1990]);
	CHECK(out[2010] < out[2001]);
	CHECK(out[3999] < out[3990]);
	CHECK(out[4010] > out[4001]);
}

TEST_CASE("a varying speed is multiplied with the uniform speed") {
	const auto e = env{{{0.0, 1.0f}, {3000.0, 0.5f}}, 0.0f, 2.0f, 1.0f};
	auto config  = blink::transform::Stretch::Config{};
	config.unit_state_id = 1;
	config.env.speed     = &e.data;
	const auto play = [](blink::transform::Stretch::Config config, float speed, auto get_varying) {
		auto stretch = blink::transform::Stretch{};
		auto p       = player{};
		config.speed = speed;
		p.play(&stretch, config, 100, get_varying);
		return p.out;
	};
	CHECK(max_difference(play(config, 1.0f, constant(1.5f)), play(config, 1.5f, nothing)) < 0.05);
	CHECK(play(config, 1.0f, constant(0.0f)).back() == doctest::Approx(0.0));
}
