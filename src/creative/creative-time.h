// C04 shared creative rational time model.
// Explicit clocks and exact rational conversions for UTC/tick/source/timeline/
// sample/frame domains, plus explicit speed-ramp/freeze/reverse/catch-up
// remapping and discrete-event sampling. Reuses no per-editor clock.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace MimitaCreative {

// Exact normalized rational. Denominator is always positive; operations throw
// std::overflow_error when an exact int64 result cannot be represented.
struct Rational {
    std::int64_t num = 0;
    std::int64_t den = 1;

    Rational() = default;
    Rational(std::int64_t numerator, std::int64_t denominator = 1);
    static Rational fromInt(std::int64_t value) { return Rational(value, 1); }

    double toDouble() const;
    std::string toString() const;
};

bool parseRational(const std::string& text, Rational& out);

Rational operator+(const Rational& a, const Rational& b);
Rational operator-(const Rational& a, const Rational& b);
Rational operator*(const Rational& a, const Rational& b);
Rational operator/(const Rational& a, const Rational& b);
Rational operator-(const Rational& a);
bool operator==(const Rational& a, const Rational& b);
bool operator!=(const Rational& a, const Rational& b);
bool operator<(const Rational& a, const Rational& b);
bool operator<=(const Rational& a, const Rational& b);
bool operator>(const Rational& a, const Rational& b);
bool operator>=(const Rational& a, const Rational& b);
Rational absRational(const Rational& value);

std::int64_t floorInt(const Rational& value);
std::int64_t ceilInt(const Rational& value);
std::int64_t roundNearestInt(const Rational& value);

enum class TimeDomain {
    UtcInstant,
    ServerTick,
    SimulationTick,
    SourceRecordingTick,
    Timeline,
    PresentationSample,
    AudioSampleIndex,
    OutputFrame,
    Animation,
};
const char* timeDomainName(TimeDomain domain);

// Explicit clock conversion helpers. Rates are rational Hz (for example
// source tick rate 60/1, output frame rate 24/1 or 24000/1001).
Rational ticksToSeconds(std::int64_t ticks, const Rational& rateHz);
std::int64_t secondsToTicksFloor(const Rational& seconds, const Rational& rateHz);
std::int64_t secondsToTicksCeil(const Rational& seconds, const Rational& rateHz);
Rational frameToTimeline(std::int64_t frame, const Rational& fps);
std::int64_t timelineToFrameFloor(const Rational& timeline, const Rational& fps);
std::int64_t timelineToFrameCeil(const Rational& timeline, const Rational& fps);
Rational sampleTimeAtIndex(std::int64_t sampleIndex, const Rational& sampleRateHz);
std::int64_t indexAtTimeFloor(const Rational& seconds,
                              const Rational& sampleRateHz);
std::int64_t frameCountForDuration(const Rational& durationSeconds,
                                   const Rational& fps);

// One explicit timeline->source segment. speed is source seconds per timeline
// second. Linear speed ramp over [timeline_start, timeline_end] integrates
// exactly to (speed_start + speed_end) / 2 * duration. Freeze is an explicit
// zero-speed hold. Reverse is a negative speed. Ripple/anchoring are expressed
// by explicit segment boundaries and source_start values; catch-up is a
// segment whose average speed closes the alignment gap.
struct TimeRemapSegment {
    Rational timeline_start;
    Rational timeline_end;
    Rational source_start;
    Rational speed_start = Rational(1, 1);
    Rational speed_end = Rational(1, 1);
    bool freeze = false;
};

class TimeRemap {
public:
    bool addSegment(const Rational& timelineStart, const Rational& timelineEnd,
                    const Rational& sourceStart, const Rational& speedStart,
                    const Rational& speedEnd, bool freeze = false,
                    std::string* error = nullptr);
    bool addSpeedRampSegment(const Rational& timelineStart,
                             const Rational& timelineEnd,
                             const Rational& sourceStart,
                             const Rational& speedStart,
                             const Rational& speedEnd,
                             std::string* error = nullptr);
    bool addConstantSpeedSegment(const Rational& timelineStart,
                                 const Rational& timelineEnd,
                                 const Rational& sourceStart,
                                 const Rational& speed,
                                 std::string* error = nullptr);
    bool addFreezeSegment(const Rational& timelineStart,
                          const Rational& timelineEnd,
                          const Rational& sourceStart,
                          std::string* error = nullptr);
    // Adds a constant-speed segment ending exactly at targetSourceAtEnd.
    bool addCatchUpSegment(const Rational& timelineStart,
                           const Rational& timelineEnd,
                           const Rational& sourceStart,
                           const Rational& targetSourceAtEnd,
                           std::string* error = nullptr);

    bool sourceAtTimeline(const Rational& timeline, Rational& outSource,
                          bool* isGap = nullptr) const;
    bool speedAtTimeline(const Rational& timeline, Rational& outSpeed) const;
    // Exact inverse for constant/freeze segments and exact endpoints; for
    // linear speed ramps the inverse root is marked approximate=true.
    bool timelineAtSource(const Rational& source, Rational& outTimeline,
                          bool* approximate = nullptr) const;

    const std::vector<TimeRemapSegment>& segments() const { return mSegments; }
    Rational sourceEnd(const TimeRemapSegment& segment) const;
    bool validate(std::string* error = nullptr) const;

private:
    std::vector<TimeRemapSegment> mSegments;
};

struct DiscreteEvent {
    std::string id;
    std::int64_t source_tick = 0;
};

struct SampledEvent {
    std::string id;
    std::int64_t source_tick = 0;
    std::int64_t output_frame = 0;
    Rational timeline_time;
    Rational source_time;
};

// Sample discrete events on the output timeline. Each event fires once at the
// first output frame at/after its exact remapped timeline boundary while
// preserving its exact recorded source tick/time and ordering for every fps.
std::vector<SampledEvent> sampleDiscreteEvents(
    const std::vector<DiscreteEvent>& events, const TimeRemap& remap,
    const Rational& outputFps, std::int64_t frameCount,
    const Rational& sourceTickRateHz = Rational(60, 1));

} // namespace MimitaCreative
