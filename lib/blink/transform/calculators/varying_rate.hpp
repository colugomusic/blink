#pragma once

#include <blink/block_positions.hpp>
#include <blink/varying.hpp>
#include <cstdint>

namespace blink {
namespace transform {
namespace calculators {

// Playback positions are normally a function of the block position, because the pitch
// (or speed) of the entire block is known in advance. That isn't true of varying
// data, so its effect on the position has to be accumulated as it arrives.
//
// This takes the positions which were calculated from the uniform data and adjusts
// them. If there has never been any varying data then it doesn't change them.
//
// Playback always starts from the same place in the sample no matter what the rate
// is, unless it starts before the beginning of the sample, in which case the gap
// before the sample is shortened or lengthened along with everything else.
struct VaryingRate {
	enum class Mode {
		// The values are multiplied with the uniform rate.
		multiply,
		// The values replace the uniform rate.
		replace,
	};
	struct Input {
		Mode mode = Mode::multiply;
		ml::DSPVector values = ml::DSPVector(1.0f);
	};
	struct Config {
		// Null if there isn't any varying data.
		const Input* input = nullptr;
		// blink_UniformData::data_offset. Positions before the left edge of the block
		// aren't heard, so playback starts at the first position after it.
		int64_t data_offset = 0;
		struct {
			BlockPositions* positions = nullptr;
			ml::DSPVector* derivatives = nullptr;
		} outputs;
	};
	auto reset() -> void {
		*this = {};
	}
	// If this is false then map_point() doesn't do anything.
	[[nodiscard]]
	auto is_active() const -> bool {
		return active_;
	}
	auto xform(const Config& config, const BlockPositions& block_positions, int count) -> void {
		if (count < 1) {
			return;
		}
		if (!config.input && !active_) {
			follow(*config.outputs.positions, block_positions, count);
			return;
		}
		if (config.input) { input_ = *config.input; }
		else              { input_ = {}; }
		if (!active_) {
			active_ = true;
			start_  = now_;
		}
		vector_beg_ = now_;
		auto& positions   = config.outputs.positions->positions;
		auto waiting_from = 0;
		for (int i = 0; i < count; i++) {
			const auto block   = double(block_positions.positions[i]);
			const auto uniform = double(positions[i]);
			if (block < now_.block) {
				waiting_ = true;
				waiting_from = i;
			}
			if (!waiting_) {
				now_.out += get_distance({block, uniform, 0.0}, i);
			}
			else if (block + double(config.data_offset) >= 0.0) {
				waiting_ = false;
				const auto start = make_start(block, uniform, i);
				for (int j = waiting_from; j < i; j++) {
					const auto before = Point{double(block_positions.positions[j]), double(positions[j]), 0.0};
					positions[j] = start.out - get_distance(before, start, i);
				}
				start_      = start;
				vector_beg_ = start;
				now_        = start;
			}
			now_.block   = block;
			now_.uniform = uniform;
			if (!waiting_) {
				positions[i] = now_.out;
			}
		}
		last_value_ = input_.values[count - 1];
		if (config.outputs.derivatives) {
			auto& derivatives = *config.outputs.derivatives;
			derivatives = input_.mode == Mode::replace ? input_.values : derivatives * input_.values;
		}
	}
	// Where playback will be, or was, when it is at the given place in the block. [uniform]
	// is the position which was calculated for it from the uniform data. Places which
	// haven't been reached yet are estimated from the current rate, so they have to be
	// mapped again each vector.
	[[nodiscard]]
	auto map_point(blink_Position block, blink_Position uniform, float* derivative = nullptr) const -> blink_Position {
		if (!active_) {
			return uniform;
		}
		const auto replace = input_.mode == Mode::replace;
		if (derivative) {
			*derivative = replace ? last_value_ : *derivative * last_value_;
		}
		const auto get_x = [replace](const Point& p) { return replace ? p.block : p.uniform; };
		const auto x     = get_x({block, uniform, 0.0});
		if (x >= get_x(now_))        { return now_.out + ((x - get_x(now_)) * last_value_); }
		if (x >= get_x(vector_beg_)) { return interpolate(vector_beg_, now_, get_x, x); }
		if (x >= get_x(start_))      { return interpolate(start_, vector_beg_, get_x, x); }
		return start_.out + (x - get_x(start_));
	}
private:
	struct Point {
		double block   = 0.0;
		double uniform = 0.0;
		double out     = 0.0;
	};
	[[nodiscard]] static
	auto interpolate(const Point& a, const Point& b, auto get_x, double x) -> double {
		const auto size = get_x(b) - get_x(a);
		return size > 0.0 ? a.out + ((b.out - a.out) * ((x - get_x(a)) / size)) : a.out;
	}
	[[nodiscard]]
	auto get_distance(const Point& from, const Point& to, int i) const -> double {
		const auto distance = input_.mode == Mode::replace ? to.block - from.block : to.uniform - from.uniform;
		return distance * input_.values[i];
	}
	[[nodiscard]]
	auto get_distance(const Point& to, int i) const -> double {
		return get_distance(now_, to, i);
	}
	[[nodiscard]]
	auto make_start(double block, double uniform, int i) const -> Point {
		if (uniform >= 0.0) {
			return {block, uniform, uniform};
		}
		return {block, uniform, (input_.mode == Mode::replace ? block : uniform) * input_.values[i]};
	}
	auto follow(const BlockPositions& positions, const BlockPositions& block_positions, int count) -> void {
		const auto uniform = double(positions.positions[count - 1]);
		now_     = {double(block_positions.positions[count - 1]), uniform, uniform};
		waiting_ = false;
	}
	Input input_;
	Point start_;      // Where playback started.
	Point vector_beg_; // The last frame of the previous vector, unless playback started in this one.
	Point now_;        // The last frame.
	float last_value_ = 1.0f;
	bool active_      = false;
	bool waiting_     = true; // Playback hasn't started yet.
};

} // calculators
} // transform
} // blink
