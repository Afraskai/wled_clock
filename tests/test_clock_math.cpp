#include "../src/clock_math.h"

#include <cstdlib>
#include <iostream>

namespace {

using adaptive_clock::ClockRing;
using adaptive_clock::HandPixels;

void require(bool condition, const char *message) {
  if (condition) return;
  std::cerr << "FAILED: " << message << '\n';
  std::exit(EXIT_FAILURE);
}

void testRingValidation() {
  const ClockRing valid{0, 39, 20};
  require(valid.isValid(40), "40-LED ring should be valid");
  require(valid.size() == 40, "40-LED ring size");
  require(!valid.isValid(39), "last LED must be below strip length");
  require(!valid.isValid(0), "empty strip should be rejected");

  const ClockRing tooSmall{0, 10, 0};
  require(tooSmall.size() == 11, "11-LED ring size");
  require(!tooSmall.isValid(11), "fewer than 12 LEDs should be rejected");

  const ClockRing oneLed{0, 0, 0};
  require(!oneLed.isValid(1), "single LED should be rejected");

  const ClockRing reversed{39, 0, 0};
  require(reversed.size() == 0, "reversed range should have size zero");
  require(!reversed.isValid(40), "first LED above last LED should be rejected");

  const ClockRing badCenter{0, 39, 40};
  require(!badCenter.isValid(40), "12h LED outside ring should be rejected");

  const ClockRing shifted{5, 44, 25};
  require(shifted.isValid(45), "shifted 40-LED ring should be valid");
  require(shifted.ledAtOffset(0) == 25, "shifted ring 12h position");
  require(shifted.ledAtOffset(20) == 5, "shifted ring wraps to first LED");

  const ClockRing large{0, 8191, 0};
  require(large.isValid(8192), "WLED ESP32 maximum rendered ring should work");
}

void testFortyLedSeconds() {
  const ClockRing ring{0, 39, 20};
  uint16_t led = 0;
  require(adaptive_clock::calculateDiscreteHand(ring, 0, 60000, false, led) &&
              led == 20,
          "0 seconds at 12h LED");
  require(adaptive_clock::calculateDiscreteHand(ring, 15000, 60000, false, led) &&
              led == 30,
          "15 seconds at quarter ring");
  require(adaptive_clock::calculateDiscreteHand(ring, 30000, 60000, false, led) &&
              led == 0,
          "30 seconds must use physical LED 0, not missing LED 40");
  require(adaptive_clock::calculateDiscreteHand(ring, 45000, 60000, false, led) &&
              led == 10,
          "45 seconds at three-quarter ring");

  for (uint32_t elapsedMs = 0; elapsedMs <= 60000; ++elapsedMs) {
    HandPixels current;
    require(adaptive_clock::calculateSmoothHand(ring, elapsedMs, 60000, current),
            "smooth hand calculation should succeed");
    require(current.primary.led <= 39 && current.secondary.led <= 39,
            "smooth hand must stay within physical LEDs");
    require(current.primary.weight + current.secondary.weight == 255,
            "crossfade weights must sum to 255");
    require(current.secondary.led == ring.ledAtOffset(
                (current.primary.led - ring.twelveOClockLed + ring.size() + 1) %
                ring.size()),
            "secondary LED must be the cyclic neighbor");

    if (elapsedMs > 0) {
      HandPixels previous;
      require(adaptive_clock::calculateSmoothHand(ring, elapsedMs - 1, 60000,
                                                  previous),
              "previous smooth hand calculation should succeed");
      const uint16_t previousOffset =
          (previous.primary.led - ring.twelveOClockLed + ring.size()) % ring.size();
      const uint16_t currentOffset =
          (current.primary.led - ring.twelveOClockLed + ring.size()) % ring.size();
      const uint16_t offsetChange =
          (currentOffset + ring.size() - previousOffset) % ring.size();
      require(offsetChange <= 1, "smooth hand must never skip a ring position");
    }
  }

  HandPixels position;
  require(adaptive_clock::calculateSmoothHand(ring, 0, 60000, position) &&
              position.primary.led == 20 && position.primary.weight == 255 &&
              position.secondary.weight == 0,
          "smooth hand starts with one fully lit LED");
  require(adaptive_clock::calculateSmoothHand(ring, 1499, 60000, position) &&
              position.primary.led == 20 && position.secondary.led == 21 &&
              position.secondary.weight == 255,
          "crossfade hands over completely before 1.5 seconds");
  require(adaptive_clock::calculateSmoothHand(ring, 1500, 60000, position) &&
              position.primary.led == 21 && position.primary.weight == 255,
          "next base position starts at exactly 1.5 seconds");
  require(adaptive_clock::calculateSmoothHand(ring, 59999, 60000, position) &&
              position.secondary.led == 20 && position.secondary.weight == 255,
          "minute boundary fades into the original 12h LED");
  require(adaptive_clock::calculateSmoothHand(ring, 60000, 60000, position) &&
              position.primary.led == 20 && position.primary.weight == 255,
          "full minute wraps continuously");
}

void testCoarseHandsAdvanceUniformly() {
  const ClockRing ring{0, 39, 20};
  uint16_t previousLed = 0;
  require(adaptive_clock::calculateDiscreteHand(ring, 0, 3600000, true,
                                                previousLed),
          "initial minute hand calculation should succeed");

  uint8_t transitions = 0;
  uint32_t previousTransitionMs = 0;
  for (uint32_t elapsedMs = 1000; elapsedMs <= 3600000; elapsedMs += 1000) {
    uint16_t led = 0;
    require(adaptive_clock::calculateDiscreteHand(ring, elapsedMs, 3600000,
                                                  true, led),
            "minute hand calculation should succeed");
    if (led == previousLed) continue;

    ++transitions;
    if (transitions == 1) {
      require(elapsedMs == 45000,
              "rounded minute hand should first advance after 45 seconds");
    } else {
      require(elapsedMs - previousTransitionMs == 90000,
              "40-LED minute hand should advance every 90 seconds");
    }
    previousTransitionMs = elapsedMs;
    previousLed = led;
  }
  require(transitions == 40, "minute hand should visit 40 positions per hour");
}

void testSixtyLedReference() {
  const ClockRing ring{0, 59, 0};
  for (uint8_t seconds = 0; seconds < 60; ++seconds) {
    uint16_t discreteLed = 0;
    HandPixels smooth;
    const uint32_t elapsedMs = static_cast<uint32_t>(seconds) * 1000;
    require(adaptive_clock::calculateDiscreteHand(ring, elapsedMs, 60000, false,
                                                  discreteLed),
            "60-LED discrete calculation should succeed");
    require(discreteLed == seconds, "60 LEDs provide one LED per second");
    require(adaptive_clock::calculateSmoothHand(ring, elapsedMs, 60000, smooth),
            "60-LED smooth calculation should succeed");
    require(smooth.primary.led == seconds && smooth.primary.weight == 255 &&
                smooth.secondary.weight == 0,
            "60-LED smooth hand is exact at whole seconds");
  }
}

void testHourMarksAndHands() {
  const uint16_t sizes[] = {12, 24, 30, 36, 40, 48, 60};
  for (uint16_t ringSize : sizes) {
    const uint16_t firstLed = 5;
    const ClockRing ring{firstLed, static_cast<uint16_t>(firstLed + ringSize - 1),
                         static_cast<uint16_t>(firstLed + ringSize / 3)};
    bool used[60] = {};
    for (uint8_t hour = 0; hour < 12; ++hour) {
      uint16_t mark = 0;
      uint16_t discreteHand = 0;
      HandPixels smoothHand;
      require(adaptive_clock::calculateHourMark(ring, hour, mark),
              "hour mark calculation should succeed");
      require(mark >= ring.firstLed && mark <= ring.lastLed,
              "hour mark must stay inside shifted ring");
      require(!used[mark - firstLed], "hour marks must be unique");
      used[mark - firstLed] = true;

      const uint64_t elapsedMs = static_cast<uint64_t>(hour) * 3600000;
      require(adaptive_clock::calculateDiscreteHand(ring, elapsedMs, 43200000,
                                                    true, discreteHand),
              "rounded hour hand calculation should succeed");
      require(discreteHand == mark, "rounded hour hand must align with hour mark");

      require(adaptive_clock::calculateSmoothHand(ring, elapsedMs, 43200000,
                                                  smoothHand),
              "smooth hour hand calculation should succeed");
      const uint16_t brightestLed =
          smoothHand.primary.weight >= smoothHand.secondary.weight
              ? smoothHand.primary.led
              : smoothHand.secondary.led;
      require(brightestLed == mark, "brightest smooth LED must match hour mark");
    }
  }

  const ClockRing ring{0, 39, 20};
  uint16_t unused = 0;
  require(!adaptive_clock::calculateHourMark(ring, 12, unused),
          "hour 12 must not create a duplicate zero mark");
}

void testColorMath() {
  constexpr uint32_t red = 0x00FF0000;
  constexpr uint32_t green = 0x0000FF00;
  constexpr uint32_t blue = 0x000000FF;
  require(adaptive_clock::scaleColor(red, 0) == 0,
          "zero weight should produce black");
  require(adaptive_clock::scaleColor(red, 255) == red,
          "full weight should preserve color");
  require(adaptive_clock::scaleColor(red, 128) == 0x00800000,
          "half weight should scale one channel");
  require(adaptive_clock::addColorsSaturating(red, green) == 0x00FFFF00,
          "red plus green should make yellow");
  require(adaptive_clock::addColorsSaturating(red, blue) == 0x00FF00FF,
          "red plus blue should make magenta");
  require(adaptive_clock::addColorsSaturating(green, blue) == 0x0000FFFF,
          "green plus blue should make cyan");
  require(adaptive_clock::addColorsSaturating(
              adaptive_clock::addColorsSaturating(red, green), blue) ==
              0x00FFFFFF,
          "all three hands should make white on collision");
  require(adaptive_clock::addColorsSaturating(0x00C80000, 0x00C80000) == red,
          "channel addition must saturate instead of overflowing");
  require(adaptive_clock::addColorsSaturating(0xFFFFFFFF, 0xFFFFFFFF) ==
              0xFFFFFFFF,
          "all RGBW channels must saturate independently");
}

void testInvalidCalculations() {
  const ClockRing ring{0, 39, 20};
  const ClockRing invalid{39, 0, 0};
  HandPixels hand;
  uint16_t led = 0;
  require(!adaptive_clock::calculateSmoothHand(ring, 0, 0, hand),
          "zero period should be rejected");
  require(!adaptive_clock::calculateDiscreteHand(ring, 0, 0, false, led),
          "zero period should be rejected for discrete hand");
  require(!adaptive_clock::calculateSmoothHand(invalid, 0, 60000, hand),
          "invalid ring should not render a smooth hand");
  require(!adaptive_clock::calculateDiscreteHand(invalid, 0, 60000, false, led),
          "invalid ring should not render a discrete hand");
}

} // namespace

int main() {
  testRingValidation();
  testFortyLedSeconds();
  testCoarseHandsAdvanceUniformly();
  testSixtyLedReference();
  testHourMarksAndHands();
  testColorMath();
  testInvalidCalculations();
  std::cout << "All adaptive clock math tests passed.\n";
  return EXIT_SUCCESS;
}
