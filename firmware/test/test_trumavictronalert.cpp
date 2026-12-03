#include "../trumavictronalert.hpp"
#include <cstdio>

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond, msg) do { \
    g_checks++; \
    if (!(cond)) { \
        g_failures++; \
        std::printf("FAIL [%s:%d] %s\n", __FILE__, __LINE__, msg); \
    } \
} while (0)

void test_normal_voltage_never_fires() {
    trumavictronalert::LowVoltageLatch latch;
    CHECK(!latch.update(13.0f), "normal voltage does not fire");
    CHECK(!latch.update(12.8f), "still-normal voltage does not fire");
    CHECK(!latch.is_low(), "not latched low");
}

void test_fires_exactly_once_on_first_drop_below_threshold() {
    trumavictronalert::LowVoltageLatch latch; // default low=12.0, clear=12.4
    CHECK(latch.update(11.9f), "first reading below threshold fires");
    CHECK(latch.is_low(), "now latched low");
    CHECK(!latch.update(11.8f), "second low reading does NOT re-fire");
    CHECK(!latch.update(11.5f), "dropping further still does not re-fire");
}

void test_does_not_clear_until_above_clear_threshold() {
    trumavictronalert::LowVoltageLatch latch;
    latch.update(11.9f); // fires, now latched
    CHECK(!latch.update(12.1f), "recovering to between low and clear thresholds does not fire (still latched)");
    CHECK(latch.is_low(), "still latched low (12.1 < clear threshold 12.4)");
    CHECK(!latch.update(12.4f), "reaching exactly the clear threshold does not fire an alert itself");
    CHECK(!latch.is_low(), "but DOES clear the latch at exactly the clear threshold");
}

void test_refires_after_a_full_recover_and_drop_cycle() {
    trumavictronalert::LowVoltageLatch latch;
    CHECK(latch.update(11.9f), "first drop fires");
    CHECK(!latch.update(12.5f), "recovery above clear threshold does not itself fire");
    CHECK(!latch.is_low(), "latch cleared after recovery");
    CHECK(latch.update(11.9f), "a SECOND drop after a full recovery fires again");
}

void test_custom_thresholds() {
    trumavictronalert::LowVoltageLatch latch(11.0f, 11.5f);
    CHECK(!latch.update(11.2f), "11.2 is above the custom 11.0 threshold, does not fire");
    CHECK(latch.update(10.9f), "10.9 is below the custom 11.0 threshold, fires");
    CHECK(!latch.update(11.2f), "11.2 is below the custom clear threshold 11.5, stays latched");
    CHECK(!latch.update(11.5f), "reaching the custom clear threshold clears but does not fire");
    CHECK(!latch.is_low(), "latch cleared with custom thresholds");
}

void test_exactly_at_low_threshold_does_not_fire() {
    // update() uses strict '<', so a reading exactly AT the threshold is
    // still considered "not low" -- matches the doc comment's intent of
    // low_threshold being the boundary, not an inclusive trigger value.
    trumavictronalert::LowVoltageLatch latch; // low=12.0
    CHECK(!latch.update(12.0f), "exactly at the low threshold does not fire");
    CHECK(!latch.is_low(), "not latched at exactly the threshold");
}

int main() {
    test_normal_voltage_never_fires();
    test_fires_exactly_once_on_first_drop_below_threshold();
    test_does_not_clear_until_above_clear_threshold();
    test_refires_after_a_full_recover_and_drop_cycle();
    test_custom_thresholds();
    test_exactly_at_low_threshold_does_not_fire();

    std::printf("\n%d/%d checks passed\n", g_checks - g_failures, g_checks);
    return g_failures == 0 ? 0 : 1;
}
