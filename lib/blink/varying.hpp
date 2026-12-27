#pragma once

#include <algorithm>
#include <array>
#include <blink.h>
#include <cassert>
#include <cstddef>
#include <span>
#include "quiet-include.hpp"
BLINK_QUIET_INCLUDE_BEGIN
#include <DSP/MLDSPGens.h>
#include <DSP/MLDSPOps.h>
BLINK_QUIET_INCLUDE_END

namespace blink::varying {

// The varying value of one parameter, smoothed over the current vector.
struct Real {
	blink_VaryingValueMode mode = blink_VaryingValueMode_Offset;
	// One for each frame.
	ml::DSPVector values;
};

// Receives the varying values of a unit's parameters. Each value glides to the next
// one over the course of one vector, which matches a host that sends one value for
// each vector.
//
//  - Keep one of these in each unit.
//  - Call update() once at the beginning of every process().
//  - Call reset() when the unit is reset.
//
// MAX_PARAMS is how many of the plugin's parameters have blink_ParamFlags_Varying.
template <size_t MAX_PARAMS>
struct Params {
	// Returns null if the parameter hasn't been given a varying value since the last
	// reset. In that case only the uniform data should be used. The pointer is valid
	// until the next update() or reset().
	[[nodiscard]]
	auto find(blink_ParamIdx param_idx) const -> const Real* {
		for (size_t i = 0; i < count_; i++) {
			if (entries_[i].param_idx.value == param_idx.value) {
				return &entries_[i].real;
			}
		}
		return nullptr;
	}
	auto update(const blink_VaryingParamData& data) -> void {
		for (const auto& value : std::span{data.values, data.count}) {
			receive(value);
		}
		for (size_t i = 0; i < count_; i++) {
			entries_[i].real.values = entries_[i].glide(entries_[i].target);
		}
	}
	auto reset() -> void {
		count_ = 0;
	}
private:
	struct Entry {
		blink_ParamIdx param_idx;
		Real real;
		float target = 0.0f;
		ml::LinearGlide glide;
	};
	auto receive(const blink_VaryingValue& value) -> void {
		for (size_t i = 0; i < count_; i++) {
			if (entries_[i].param_idx.value == value.param_idx.value) {
				set(&entries_[i], value);
				return;
			}
		}
		if (count_ == MAX_PARAMS) {
			assert (false && "MAX_PARAMS is too small");
			return;
		}
		auto& entry = entries_[count_++];
		entry.param_idx = value.param_idx;
		entry.glide.setGlideTimeInSamples(float(kFloatsPerDSPVector));
		snap(&entry, value);
	}
	static auto set(Entry* entry, const blink_VaryingValue& value) -> void {
		if (entry->real.mode != value.mode) {
			// An offset and an override aren't comparable, so there's
			// nothing sensible to glide from.
			snap(entry, value);
			return;
		}
		entry->target = value.value;
	}
	static auto snap(Entry* entry, const blink_VaryingValue& value) -> void {
		entry->real.mode = value.mode;
		entry->target    = value.value;
		entry->glide.setValue(value.value);
	}
	std::array<Entry, MAX_PARAMS> entries_;
	size_t count_ = 0;
};

// How an offset is combined with the uniform value. This has to be equivalent to the
// blink_ApplyOffsetFn of the parameter, which is a sum unless the plugin or the
// standard parameter says otherwise.
struct Sum      { template <typename T> auto operator()(const T& value, const T& offset) const -> T { return value + offset; } };
struct Multiply { template <typename T> auto operator()(const T& value, const T& offset) const -> T { return value * offset; } };

// Combines the uniform value of a parameter with its varying value.
template <typename ApplyOffset = Sum> [[nodiscard]]
auto apply(const Real* varying, const ml::DSPVector& uniform, ApplyOffset apply_offset = {}) -> ml::DSPVector {
	if (!varying)                                          { return uniform; }
	if (varying->mode == blink_VaryingValueMode_Override) { return varying->values; }
	return apply_offset(uniform, varying->values);
}

// For parameters which are only read once per vector.
template <typename ApplyOffset = Sum> [[nodiscard]]
auto apply(const Real* varying, float uniform, ApplyOffset apply_offset = {}) -> float {
	if (!varying)                                          { return uniform; }
	if (varying->mode == blink_VaryingValueMode_Override) { return varying->values[0]; }
	return apply_offset(uniform, varying->values[0]);
}

// The range only applies if there is a varying value. The uniform data is already
// in the range which the host allows.
template <typename ApplyOffset = Sum> [[nodiscard]]
auto apply(const Real* varying, const ml::DSPVector& uniform, blink_Range range, ApplyOffset apply_offset = {}) -> ml::DSPVector {
	if (!varying) { return uniform; }
	return ml::clamp(apply(varying, uniform, apply_offset), ml::DSPVector(range.min), ml::DSPVector(range.max));
}

template <typename ApplyOffset = Sum> [[nodiscard]]
auto apply(const Real* varying, float uniform, blink_Range range, ApplyOffset apply_offset = {}) -> float {
	if (!varying) { return uniform; }
	return std::clamp(apply(varying, uniform, apply_offset), range.min, range.max);
}

} // blink::varying
