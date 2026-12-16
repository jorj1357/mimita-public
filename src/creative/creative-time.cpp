// C04 shared creative rational time model.
#include "creative/creative-time.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace MimitaCreative {

namespace {

void setError(std::string* error, const std::string& message)
{
    if (error) *error = message;
}

std::int64_t checkedInt64(__int128 value)
{
    if (value > static_cast<__int128>(std::numeric_limits<std::int64_t>::max()) ||
        value < static_cast<__int128>(std::numeric_limits<std::int64_t>::min())) {
        throw std::overflow_error("rational out of int64 range");
    }
    return static_cast<std::int64_t>(value);
}

void normalizeRational(__int128 numerator, __int128 denominator,
                       std::int64_t& outNum, std::int64_t& outDen)
{
    if (denominator == 0) throw std::invalid_argument("zero rational denominator");
    if (denominator < 0) {
        numerator = -numerator;
        denominator = -denominator;
    }
    const __int128 absNum = numerator < 0 ? -numerator : numerator;
    std::uint64_t un = static_cast<std::uint64_t>(absNum);
    std::uint64_t ud = static_cast<std::uint64_t>(denominator);
    const std::uint64_t divisor = std::gcd(un, ud);
    if (divisor > 1) {
        numerator /= static_cast<__int128>(divisor);
        denominator /= static_cast<__int128>(divisor);
    }
    outNum = checkedInt64(numerator);
    outDen = checkedInt64(denominator);
}

__int128 floorDiv128(__int128 numerator, __int128 denominator)
{
    if (numerator >= 0) return numerator / denominator;
    return -((-numerator + denominator - 1) / denominator);
}

bool rationalLess(const Rational& a, const Rational& b)
{
    return static_cast<__int128>(a.num) * b.den <
           static_cast<__int128>(b.num) * a.den;
}

} // namespace

Rational::Rational(std::int64_t numerator, std::int64_t denominator)
{
    normalizeRational(numerator, denominator, num, den);
}

double Rational::toDouble() const
{
    return static_cast<double>(num) / static_cast<double>(den);
}

std::string Rational::toString() const
{
    return std::to_string(num) + "/" + std::to_string(den);
}

bool parseRational(const std::string& text, Rational& out)
{
    if (text.empty()) return false;
    try {
        const std::size_t slash = text.find('/');
        if (slash == std::string::npos) {
            std::size_t consumed = 0;
            const long long value = std::stoll(text, &consumed, 10);
            if (consumed != text.size()) return false;
            out = Rational(static_cast<std::int64_t>(value), 1);
            return true;
        }
        std::size_t consumed = 0;
        const long long numerator = std::stoll(text.substr(0, slash), &consumed, 10);
        if (consumed != slash) return false;
        const std::string denominatorText = text.substr(slash + 1);
        if (denominatorText.empty()) return false;
        const long long denominator =
            std::stoll(denominatorText, &consumed, 10);
        if (consumed != denominatorText.size()) return false;
        out = Rational(static_cast<std::int64_t>(numerator),
                       static_cast<std::int64_t>(denominator));
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

Rational operator+(const Rational& a, const Rational& b)
{
    Rational out;
    normalizeRational(static_cast<__int128>(a.num) * b.den +
                          static_cast<__int128>(b.num) * a.den,
                      static_cast<__int128>(a.den) * b.den, out.num, out.den);
    return out;
}

Rational operator-(const Rational& a, const Rational& b)
{
    Rational out;
    normalizeRational(static_cast<__int128>(a.num) * b.den -
                          static_cast<__int128>(b.num) * a.den,
                      static_cast<__int128>(a.den) * b.den, out.num, out.den);
    return out;
}

Rational operator*(const Rational& a, const Rational& b)
{
    Rational out;
    normalizeRational(static_cast<__int128>(a.num) * b.num,
                      static_cast<__int128>(a.den) * b.den, out.num, out.den);
    return out;
}

Rational operator/(const Rational& a, const Rational& b)
{
    if (b.num == 0) throw std::invalid_argument("division by zero rational");
    Rational out;
    normalizeRational(static_cast<__int128>(a.num) * b.den,
                      static_cast<__int128>(a.den) * b.num, out.num, out.den);
    return out;
}

Rational operator-(const Rational& a)
{
    Rational out;
    normalizeRational(-static_cast<__int128>(a.num), a.den, out.num, out.den);
    return out;
}

bool operator==(const Rational& a, const Rational& b)
{
    return a.num == b.num && a.den == b.den;
}

bool operator!=(const Rational& a, const Rational& b) { return !(a == b); }
bool operator<(const Rational& a, const Rational& b) { return rationalLess(a, b); }
bool operator<=(const Rational& a, const Rational& b) { return !rationalLess(b, a); }
bool operator>(const Rational& a, const Rational& b) { return rationalLess(b, a); }
bool operator>=(const Rational& a, const Rational& b) { return !rationalLess(a, b); }

Rational absRational(const Rational& value)
{
    return value.num < 0 ? -value : value;
}

std::int64_t floorInt(const Rational& value)
{
    return checkedInt64(floorDiv128(value.num, value.den));
}

std::int64_t ceilInt(const Rational& value)
{
    return checkedInt64(-floorDiv128(-static_cast<__int128>(value.num), value.den));
}

std::int64_t roundNearestInt(const Rational& value)
{
    const __int128 shifted = static_cast<__int128>(value.num) * 2 + value.den;
    return checkedInt64(floorDiv128(shifted, static_cast<__int128>(value.den) * 2));
}

const char* timeDomainName(TimeDomain domain)
{
    switch (domain) {
        case TimeDomain::UtcInstant: return "utc";
        case TimeDomain::ServerTick: return "server_tick";
        case TimeDomain::SimulationTick: return "simulation_tick";
        case TimeDomain::SourceRecordingTick: return "source_recording_tick";
        case TimeDomain::Timeline: return "timeline";
        case TimeDomain::PresentationSample: return "presentation_sample";
        case TimeDomain::AudioSampleIndex: return "audio_sample_index";
        case TimeDomain::OutputFrame: return "output_frame";
        case TimeDomain::Animation: return "animation";
    }
    return "timeline";
}

Rational ticksToSeconds(std::int64_t ticks, const Rational& rateHz)
{
    if (rateHz.num <= 0) throw std::invalid_argument("rate must be positive");
    return Rational(ticks, 1) / rateHz;
}

std::int64_t secondsToTicksFloor(const Rational& seconds, const Rational& rateHz)
{
    if (rateHz.num <= 0) throw std::invalid_argument("rate must be positive");
    return floorInt(seconds * rateHz);
}

std::int64_t secondsToTicksCeil(const Rational& seconds, const Rational& rateHz)
{
    if (rateHz.num <= 0) throw std::invalid_argument("rate must be positive");
    return ceilInt(seconds * rateHz);
}

Rational frameToTimeline(std::int64_t frame, const Rational& fps)
{
    if (fps.num <= 0) throw std::invalid_argument("fps must be positive");
    return Rational(frame, 1) / fps;
}

std::int64_t timelineToFrameFloor(const Rational& timeline, const Rational& fps)
{
    if (fps.num <= 0) throw std::invalid_argument("fps must be positive");
    return floorInt(timeline * fps);
}

std::int64_t timelineToFrameCeil(const Rational& timeline, const Rational& fps)
{
    if (fps.num <= 0) throw std::invalid_argument("fps must be positive");
    return ceilInt(timeline * fps);
}

Rational sampleTimeAtIndex(std::int64_t sampleIndex, const Rational& sampleRateHz)
{
    if (sampleRateHz.num <= 0) throw std::invalid_argument("sample rate must be positive");
    return Rational(sampleIndex, 1) / sampleRateHz;
}

std::int64_t indexAtTimeFloor(const Rational& seconds, const Rational& sampleRateHz)
{
    if (sampleRateHz.num <= 0) throw std::invalid_argument("sample rate must be positive");
    return floorInt(seconds * sampleRateHz);
}

std::int64_t frameCountForDuration(const Rational& durationSeconds, const Rational& fps)
{
    if (fps.num <= 0) throw std::invalid_argument("fps must be positive");
    if (durationSeconds.num < 0) throw std::invalid_argument("duration must be non-negative");
    return ceilInt(durationSeconds * fps);
}

Rational TimeRemap::sourceEnd(const TimeRemapSegment& segment) const
{
    if (segment.freeze) return segment.source_start;
    const Rational duration = segment.timeline_end - segment.timeline_start;
    const Rational averageSpeed =
        (segment.speed_start + segment.speed_end) / Rational(2, 1);
    return segment.source_start + averageSpeed * duration;
}

bool TimeRemap::addSegment(const Rational& timelineStart, const Rational& timelineEnd,
                           const Rational& sourceStart, const Rational& speedStart,
                           const Rational& speedEnd, bool freeze,
                           std::string* error)
{
    if (!(timelineStart < timelineEnd)) {
        setError(error, "remap segment timeline_end must be after timeline_start");
        return false;
    }
    if (freeze && (speedStart != Rational(0, 1) || speedEnd != Rational(0, 1))) {
        setError(error, "freeze segment requires zero speed");
        return false;
    }
    const Rational sourceStartValue = sourceStart;
    if (!mSegments.empty()) {
        const TimeRemapSegment& previous = mSegments.back();
        if (timelineStart < previous.timeline_end) {
            setError(error, "remap segments overlap");
            return false;
        }
        if (timelineStart == previous.timeline_end &&
            sourceStartValue != sourceEnd(previous)) {
            setError(error, "contiguous remap segment must preserve source continuity");
            return false;
        }
    }
    TimeRemapSegment segment;
    segment.timeline_start = timelineStart;
    segment.timeline_end = timelineEnd;
    segment.source_start = sourceStartValue;
    segment.speed_start = speedStart;
    segment.speed_end = speedEnd;
    segment.freeze = freeze;
    mSegments.push_back(segment);
    return true;
}

bool TimeRemap::addSpeedRampSegment(const Rational& timelineStart,
                                    const Rational& timelineEnd,
                                    const Rational& sourceStart,
                                    const Rational& speedStart,
                                    const Rational& speedEnd,
                                    std::string* error)
{
    return addSegment(timelineStart, timelineEnd, sourceStart, speedStart,
                      speedEnd, false, error);
}

bool TimeRemap::addConstantSpeedSegment(const Rational& timelineStart,
                                        const Rational& timelineEnd,
                                        const Rational& sourceStart,
                                        const Rational& speed,
                                        std::string* error)
{
    const bool freeze = speed == Rational(0, 1);
    return addSegment(timelineStart, timelineEnd, sourceStart, speed, speed,
                      freeze, error);
}

bool TimeRemap::addFreezeSegment(const Rational& timelineStart,
                                 const Rational& timelineEnd,
                                 const Rational& sourceStart,
                                 std::string* error)
{
    return addSegment(timelineStart, timelineEnd, sourceStart, Rational(0, 1),
                      Rational(0, 1), true, error);
}

bool TimeRemap::addCatchUpSegment(const Rational& timelineStart,
                                  const Rational& timelineEnd,
                                  const Rational& sourceStart,
                                  const Rational& targetSourceAtEnd,
                                  std::string* error)
{
    if (!(timelineStart < timelineEnd)) {
        setError(error, "catch-up timeline_end must be after timeline_start");
        return false;
    }
    const Rational duration = timelineEnd - timelineStart;
    const Rational speed = (targetSourceAtEnd - sourceStart) / duration;
    return addConstantSpeedSegment(timelineStart, timelineEnd, sourceStart, speed,
                                   error);
}

bool TimeRemap::sourceAtTimeline(const Rational& timeline, Rational& outSource,
                                 bool* isGap) const
{
    if (isGap) *isGap = false;
    for (const auto& segment : mSegments) {
        if (timeline < segment.timeline_start || timeline > segment.timeline_end)
            continue;
        const Rational offset = timeline - segment.timeline_start;
        const Rational duration = segment.timeline_end - segment.timeline_start;
        if (segment.freeze) {
            outSource = segment.source_start;
            return true;
        }
        const Rational speedDelta = segment.speed_end - segment.speed_start;
        outSource = segment.source_start + segment.speed_start * offset +
                    speedDelta * offset * offset / (Rational(2, 1) * duration);
        return true;
    }
    if (isGap) *isGap = true;
    return false;
}

bool TimeRemap::speedAtTimeline(const Rational& timeline, Rational& outSpeed) const
{
    for (const auto& segment : mSegments) {
        if (timeline < segment.timeline_start || timeline > segment.timeline_end)
            continue;
        if (segment.freeze) {
            outSpeed = Rational(0, 1);
            return true;
        }
        if (timeline == segment.timeline_end) {
            outSpeed = segment.speed_end;
            return true;
        }
        const Rational duration = segment.timeline_end - segment.timeline_start;
        const Rational fraction = (timeline - segment.timeline_start) / duration;
        outSpeed = segment.speed_start +
                   (segment.speed_end - segment.speed_start) * fraction;
        return true;
    }
    return false;
}

bool TimeRemap::timelineAtSource(const Rational& source, Rational& outTimeline,
                                 bool* approximate) const
{
    if (approximate) *approximate = false;
    for (const auto& segment : mSegments) {
        const Rational s0 = segment.source_start;
        const Rational s1 = sourceEnd(segment);
        const Rational low = s0 < s1 ? s0 : s1;
        const Rational high = s0 < s1 ? s1 : s0;
        if (source < low || source > high) continue;
        if (segment.freeze || segment.speed_start == segment.speed_end) {
            const Rational speed = segment.speed_start;
            if (speed == Rational(0, 1)) {
                if (source == s0) {
                    outTimeline = segment.timeline_start;
                    return true;
                }
                continue;
            }
            const Rational offset = (source - s0) / speed;
            const Rational timeline = segment.timeline_start + offset;
            if (timeline < segment.timeline_start ||
                timeline > segment.timeline_end)
                continue;
            outTimeline = timeline;
            return true;
        }
        if (source == s0) {
            outTimeline = segment.timeline_start;
            return true;
        }
        if (source == s1) {
            outTimeline = segment.timeline_end;
            return true;
        }
        const Rational duration = segment.timeline_end - segment.timeline_start;
        const long double d = duration.toDouble();
        const long double v0 = segment.speed_start.toDouble();
        const long double v1 = segment.speed_end.toDouble();
        const long double c = (s0 - source).toDouble();
        const long double a = (v1 - v0) / (2.0L * d);
        const long double b = v0;
        long double root = -1.0L;
        if (std::fabs(a) < 1e-18L) {
            if (std::fabs(b) > 1e-18L) root = -c / b;
        } else {
            long double discriminant = b * b - 4.0L * a * c;
            if (discriminant < 0.0L) discriminant = 0.0L;
            const long double sqrtD = std::sqrt(discriminant);
            const long double r1 = (-b + sqrtD) / (2.0L * a);
            const long double r2 = (-b - sqrtD) / (2.0L * a);
            const long double eps = 1e-9L;
            if (r1 >= -eps && r1 <= d + eps) root = r1;
            else if (r2 >= -eps && r2 <= d + eps) root = r2;
        }
        if (root < 0.0L || root > d) continue;
        const long double maxOffset = static_cast<long double>(
            std::numeric_limits<std::int64_t>::max() / 1000000LL);
        long double clampedOffset = std::clamp(root, 0.0L, d);
        if (clampedOffset > maxOffset) clampedOffset = maxOffset;
        Rational offset(static_cast<std::int64_t>(std::llround(clampedOffset * 1000000.0L)),
                        1000000);
        if (offset > duration) offset = duration;
        outTimeline = segment.timeline_start + offset;
        if (approximate) *approximate = true;
        return true;
    }
    return false;
}

bool TimeRemap::validate(std::string* error) const
{
    for (std::size_t i = 0; i < mSegments.size(); ++i) {
        const auto& segment = mSegments[i];
        if (!(segment.timeline_start < segment.timeline_end)) {
            setError(error, "remap segment timeline range is invalid");
            return false;
        }
        if (segment.freeze &&
            (segment.speed_start != Rational(0, 1) ||
             segment.speed_end != Rational(0, 1))) {
            setError(error, "freeze segment has non-zero speed");
            return false;
        }
        if (i > 0) {
            const auto& previous = mSegments[i - 1];
            if (segment.timeline_start < previous.timeline_end) {
                setError(error, "remap segments overlap");
                return false;
            }
            if (segment.timeline_start == previous.timeline_end &&
                segment.source_start != sourceEnd(previous)) {
                setError(error, "remap segments are not source-continuous");
                return false;
            }
        }
    }
    return true;
}

std::vector<SampledEvent> sampleDiscreteEvents(
    const std::vector<DiscreteEvent>& events, const TimeRemap& remap,
    const Rational& outputFps, std::int64_t frameCount,
    const Rational& sourceTickRateHz)
{
    std::vector<SampledEvent> out;
    for (const auto& event : events) {
        const Rational sourceTime =
            ticksToSeconds(event.source_tick, sourceTickRateHz);
        Rational timelineTime;
        if (!remap.timelineAtSource(sourceTime, timelineTime)) continue;
        const std::int64_t frame = ceilInt(timelineTime * outputFps);
        if (frame < 0) continue;
        if (frameCount >= 0 && frame >= frameCount) continue;
        SampledEvent sampled;
        sampled.id = event.id;
        sampled.source_tick = event.source_tick;
        sampled.output_frame = frame;
        sampled.timeline_time = timelineTime;
        sampled.source_time = sourceTime;
        out.push_back(std::move(sampled));
    }
    std::sort(out.begin(), out.end(), [](const SampledEvent& a, const SampledEvent& b) {
        if (a.output_frame != b.output_frame) return a.output_frame < b.output_frame;
        if (a.source_tick != b.source_tick) return a.source_tick < b.source_tick;
        return a.id < b.id;
    });
    return out;
}

} // namespace MimitaCreative
