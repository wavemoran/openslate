#include "slate_charge_mode.h"
#include "unity.h"

static slate_charge_mode_t m;
static slate_charge_start_t in;

void setUp(void)
{
    slate_charge_mode_init(&m);
    in = (slate_charge_start_t){ .power_on_reset = true, .pmic_ok = true, .source_ok = true,
                                 .source = SLATE_CHARGE_SRC_VBUS, .battery_ok = true, .vbus_good = true,
                                 .battery_present = true, .percent = 50 };
}
void tearDown(void) {}

#define CHARGING SLATE_CHARGE_START_CHARGING
#define NORMAL   SLATE_CHARGE_START_NORMAL

void test_start_decision_all_good(void)
{
    TEST_ASSERT_EQUAL(CHARGING, slate_charge_mode_decide(&in));
    in.percent = 0;
    TEST_ASSERT_EQUAL(CHARGING, slate_charge_mode_decide(&in));
    in.percent = 100;
    in.source = SLATE_CHARGE_SRC_VBUS | 0x10 | 0x08;   // other bits do not matter
    TEST_ASSERT_EQUAL(CHARGING, slate_charge_mode_decide(&in));
}

void test_start_decision_each_doubt_means_normal_start(void)
{
    in.power_on_reset = false;
    TEST_ASSERT_EQUAL(NORMAL, slate_charge_mode_decide(&in));
    setUp();
    in.pmic_ok = false;
    TEST_ASSERT_EQUAL(NORMAL, slate_charge_mode_decide(&in));
    setUp();
    in.source_ok = false;
    TEST_ASSERT_EQUAL(NORMAL, slate_charge_mode_decide(&in));
    setUp();
    in.battery_ok = false;
    TEST_ASSERT_EQUAL(NORMAL, slate_charge_mode_decide(&in));
    setUp();
    in.source = 0;   // not powered on by USB
    TEST_ASSERT_EQUAL(NORMAL, slate_charge_mode_decide(&in));
    setUp();
    in.source = SLATE_CHARGE_SRC_VBUS | SLATE_CHARGE_SRC_PWR_KEY;   // the key switched it on
    TEST_ASSERT_EQUAL(NORMAL, slate_charge_mode_decide(&in));
    setUp();
    in.source = SLATE_CHARGE_SRC_PWR_KEY;
    TEST_ASSERT_EQUAL(NORMAL, slate_charge_mode_decide(&in));
    setUp();
    in.vbus_good = false;   // a power-on reset with USB gone is not a power-off request
    TEST_ASSERT_EQUAL(NORMAL, slate_charge_mode_decide(&in));
    setUp();
    in.battery_present = false;
    TEST_ASSERT_EQUAL(NORMAL, slate_charge_mode_decide(&in));
    setUp();
    in.percent = -1;
    TEST_ASSERT_EQUAL(NORMAL, slate_charge_mode_decide(&in));
    setUp();
    in.percent = 101;
    TEST_ASSERT_EQUAL(NORMAL, slate_charge_mode_decide(&in));
}

void test_requested_restart_needs_no_power_on_source(void)
{
    in.power_on_reset = false;
    in.restart_requested = true;
    in.source = 0;
    in.source_ok = false;
    TEST_ASSERT_EQUAL(CHARGING, slate_charge_mode_decide(&in));
    in.source = SLATE_CHARGE_SRC_PWR_KEY;   // even a latched key bit
    in.source_ok = true;
    TEST_ASSERT_EQUAL(CHARGING, slate_charge_mode_decide(&in));
}

void test_requested_restart_doubts(void)
{
    in.power_on_reset = false;
    in.restart_requested = true;
    in.pmic_ok = false;
    TEST_ASSERT_EQUAL(NORMAL, slate_charge_mode_decide(&in));
    in.pmic_ok = true;
    in.battery_ok = false;
    TEST_ASSERT_EQUAL(NORMAL, slate_charge_mode_decide(&in));
    in.battery_ok = true;
    in.battery_present = false;
    TEST_ASSERT_EQUAL(NORMAL, slate_charge_mode_decide(&in));
    in.battery_present = true;
    in.percent = -1;
    TEST_ASSERT_EQUAL(NORMAL, slate_charge_mode_decide(&in));
}

void test_requested_restart_without_usb_powers_off(void)
{
    in.power_on_reset = false;
    in.restart_requested = true;
    in.vbus_good = false;
    TEST_ASSERT_EQUAL(SLATE_CHARGE_START_POWER_OFF, slate_charge_mode_decide(&in));
    in.battery_present = false;   // VBUS gone is VBUS gone
    TEST_ASSERT_EQUAL(SLATE_CHARGE_START_POWER_OFF, slate_charge_mode_decide(&in));
    in.battery_ok = false;   // but an unread state is doubt
    TEST_ASSERT_EQUAL(NORMAL, slate_charge_mode_decide(&in));
}

void test_off_restarts_only_when_everything_is_good(void)
{
    TEST_ASSERT_TRUE(slate_charge_mode_off_restarts(true, true, true, 0));
    TEST_ASSERT_TRUE(slate_charge_mode_off_restarts(true, true, true, 100));
    TEST_ASSERT_FALSE(slate_charge_mode_off_restarts(false, true, true, 50));
    TEST_ASSERT_FALSE(slate_charge_mode_off_restarts(true, false, true, 50));
    TEST_ASSERT_FALSE(slate_charge_mode_off_restarts(true, true, false, 50));
    TEST_ASSERT_FALSE(slate_charge_mode_off_restarts(true, true, true, -1));
    TEST_ASSERT_FALSE(slate_charge_mode_off_restarts(true, true, true, 101));
}

void test_key_press_starts_on_press_not_release(void)
{
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_NONE, slate_charge_mode_key(&m, false, 1000));
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_NONE, slate_charge_mode_key(&m, false, 1050));
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_NONE, slate_charge_mode_key(&m, true, 1100));   // first sample: not yet
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_START, slate_charge_mode_key(&m, true, 1120));  // confirmed
}

void test_key_bounce_does_not_start(void)
{
    slate_charge_mode_key(&m, false, 1000);
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_NONE, slate_charge_mode_key(&m, true, 1020));
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_NONE, slate_charge_mode_key(&m, false, 1040));
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_NONE, slate_charge_mode_key(&m, false, 1060));
}

void test_key_held_at_the_first_sample_is_ignored_until_let_go(void)
{
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_NONE, slate_charge_mode_key(&m, true, 1000));
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_NONE, slate_charge_mode_key(&m, true, 1020));
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_NONE, slate_charge_mode_key(&m, false, 1040));
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_NONE, slate_charge_mode_key(&m, false, 1060));
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_NONE, slate_charge_mode_key(&m, true, 1080));
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_START, slate_charge_mode_key(&m, true, 1100));
}

void test_key_start_comes_once_while_held(void)
{
    slate_charge_mode_key(&m, false, 1000);
    slate_charge_mode_key(&m, true, 1020);
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_START, slate_charge_mode_key(&m, true, 1040));
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_NONE, slate_charge_mode_key(&m, true, 1060));
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_NONE, slate_charge_mode_key(&m, true, 3000));
}

void test_power_off_after_two_unplugged_reads(void)
{
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_NONE, slate_charge_mode_vbus(&m, true, true, 1000));
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_NONE, slate_charge_mode_vbus(&m, true, false, 2000));
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_POWER_OFF, slate_charge_mode_vbus(&m, true, false, 3000));
}

void test_one_unplugged_read_is_not_enough(void)
{
    slate_charge_mode_vbus(&m, true, false, 1000);
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_NONE, slate_charge_mode_vbus(&m, true, true, 2000));   // a glitch
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_NONE, slate_charge_mode_vbus(&m, true, false, 3000));
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_POWER_OFF, slate_charge_mode_vbus(&m, true, false, 4000));
}

void test_failed_reads_are_not_unplugged(void)
{
    for (uint32_t t = 1000; t < 20000; t += 1000) {
        TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_NONE, slate_charge_mode_vbus(&m, false, false, t));
    }
    // A failed read breaks the run.
    slate_charge_mode_vbus(&m, true, false, 21000);
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_NONE, slate_charge_mode_vbus(&m, false, false, 22000));
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_NONE, slate_charge_mode_vbus(&m, true, false, 23000));
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_POWER_OFF, slate_charge_mode_vbus(&m, true, false, 24000));
}

void test_power_off_repeats_until_the_caller_acts(void)
{
    slate_charge_mode_vbus(&m, true, false, 1000);
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_POWER_OFF, slate_charge_mode_vbus(&m, true, false, 2000));
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_POWER_OFF, slate_charge_mode_vbus(&m, true, false, 3000));   // key was down
    for (int i = 0; i < 300; i++) {   // the counter does not wrap
        slate_charge_mode_vbus(&m, true, false, 4000);
    }
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_POWER_OFF, slate_charge_mode_vbus(&m, true, false, 5000));
}

void test_retry_every_few_seconds_after_an_attempt(void)
{
    slate_charge_mode_vbus(&m, true, false, 1000);
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_POWER_OFF, slate_charge_mode_vbus(&m, true, false, 2000));
    slate_charge_mode_off_attempted(&m, 2000);
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_NONE, slate_charge_mode_vbus(&m, true, false, 3000));
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_NONE, slate_charge_mode_vbus(&m, true, false, 4999));
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_POWER_OFF, slate_charge_mode_vbus(&m, true, false, 5000));
    slate_charge_mode_off_attempted(&m, 5000);
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_NONE, slate_charge_mode_vbus(&m, true, false, 6000));
    // Failed reads do not stop the retry: the decision was made.
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_POWER_OFF, slate_charge_mode_vbus(&m, false, false, 8000));
}

void test_vbus_back_after_an_attempt_starts_normally(void)
{
    slate_charge_mode_vbus(&m, true, false, 1000);
    slate_charge_mode_vbus(&m, true, false, 2000);
    slate_charge_mode_off_attempted(&m, 2000);
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_START, slate_charge_mode_vbus(&m, true, true, 2500));
    // The state is clear: it needs two reads again.
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_NONE, slate_charge_mode_vbus(&m, true, false, 3000));
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_POWER_OFF, slate_charge_mode_vbus(&m, true, false, 4000));
}

void test_retry_time_survives_clock_wraparound(void)
{
    const uint32_t t = 0xFFFFFFFFu - 1000u;
    slate_charge_mode_vbus(&m, true, false, t);
    slate_charge_mode_vbus(&m, true, false, t + 1000);
    slate_charge_mode_off_attempted(&m, t + 1000);   // wraps past zero
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_NONE, slate_charge_mode_vbus(&m, true, false, t + 2000));
    TEST_ASSERT_EQUAL(SLATE_CHARGE_EVENT_POWER_OFF, slate_charge_mode_vbus(&m, true, false, t + 1000 + SLATE_CHARGE_OFF_RETRY_MS));
}

void test_screen_state(void)
{
    TEST_ASSERT_EQUAL(SLATE_CHARGE_STATE_CHARGING, slate_charge_state(62, true));
    TEST_ASSERT_EQUAL(SLATE_CHARGE_STATE_CHARGING, slate_charge_state(100, true));
    TEST_ASSERT_EQUAL(SLATE_CHARGE_STATE_CHARGED, slate_charge_state(100, false));
    TEST_ASSERT_EQUAL(SLATE_CHARGE_STATE_PLUGGED_IN, slate_charge_state(99, false));
    TEST_ASSERT_EQUAL(SLATE_CHARGE_STATE_PLUGGED_IN, slate_charge_state(0, false));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_start_decision_all_good);
    RUN_TEST(test_start_decision_each_doubt_means_normal_start);
    RUN_TEST(test_requested_restart_needs_no_power_on_source);
    RUN_TEST(test_requested_restart_doubts);
    RUN_TEST(test_requested_restart_without_usb_powers_off);
    RUN_TEST(test_off_restarts_only_when_everything_is_good);
    RUN_TEST(test_key_press_starts_on_press_not_release);
    RUN_TEST(test_key_bounce_does_not_start);
    RUN_TEST(test_key_held_at_the_first_sample_is_ignored_until_let_go);
    RUN_TEST(test_key_start_comes_once_while_held);
    RUN_TEST(test_power_off_after_two_unplugged_reads);
    RUN_TEST(test_one_unplugged_read_is_not_enough);
    RUN_TEST(test_failed_reads_are_not_unplugged);
    RUN_TEST(test_power_off_repeats_until_the_caller_acts);
    RUN_TEST(test_retry_every_few_seconds_after_an_attempt);
    RUN_TEST(test_vbus_back_after_an_attempt_starts_normally);
    RUN_TEST(test_retry_time_survives_clock_wraparound);
    RUN_TEST(test_screen_state);
    return UNITY_END();
}
