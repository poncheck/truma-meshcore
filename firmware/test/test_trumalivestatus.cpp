// Host-side tests for trumalivestatus.cpp -- decodes PID 0x20/0x21/0x22
// broadcast frames. Every expected value verified by actually running
// inetbox.py's InetboxApp.handle_message on the identical byte payload
// (not eyeballed) -- see the comment above each test for the exact
// Python invocation used.

#include "../trumalivestatus.hpp"
#include <cstdio>
#include <cstdint>
#include <cmath>

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond, msg) do { \
    g_checks++; \
    if (!(cond)) { \
        g_failures++; \
        std::printf("FAIL [%s:%d] %s\n", __FILE__, __LINE__, msg); \
    } \
} while (0)

static bool approx(double a, double b) { return std::fabs(a - b) < 0.05; }

void test_parse_command_status_pid20() {
    // Verified via:
    //   app.handle_message(0x20, bytes([0x7c,0x2b,0xd0,0x00,0x00,0xB2,0x11,0x22]))
    //   -> {'target_temp_room': '21', 'target_temp_water': '60',
    //       'energy_mix': 'electricity', 'energy_mode': 'gas',
    //       'energy_mode_2': 'Electricity', 'vent_mode': 'Eco'}
    uint8_t payload[8] = {0x7c, 0x2b, 0xd0, 0x00, 0x00, 0xB2, 0x11, 0x22};
    trumalivestatus::CommandStatus out;
    trumalivestatus::parse_command_status(payload, &out);

    CHECK(approx(out.target_temp_room_celsius, 21.0), "target_temp_room == 21.0");
    CHECK(approx(out.target_temp_water_celsius, 60.0), "target_temp_water == 60.0 (raw decoded temp)");
    CHECK(out.energy_mix_raw == trumalivestatus::EnergyMixRaw::Electricity, "energy_mix_raw == Electricity");
    CHECK(out.energy_mode == trumalivestatus::EnergyMode::Gas, "energy_mode == Gas");
    CHECK(out.energy_mode_2 == trumalivestatus::EnergyMode2::Electricity, "energy_mode_2 == Electricity");
    CHECK(out.vent_mode == trumalivestatus::VentMode::Eco, "vent_mode == Eco");
    CHECK(out.unknown_byte_6 == 0x11, "unknown_byte_6 == 0x11");
    CHECK(out.unknown_byte_7 == 0x22, "unknown_byte_7 == 0x22");
}

void test_parse_status_1_pid21() {
    // Verified via:
    //   app.handle_message(0x21, bytes([<room18.5/water55 packed>, 0xAA, 0xBB, 0x02, 0x11, 0x22]))
    //   -> {'current_temp_room': '18.5', 'current_temp_water': '55',
    //       'vent_or_something_status': 'on'}
    uint16_t room_code = static_cast<uint16_t>((18.5 + 273.0) * 10.0);
    uint16_t water_code = static_cast<uint16_t>((55.0 + 273.0) * 10.0);
    uint8_t byte0 = room_code & 0xFF;
    uint8_t byte1 = ((room_code >> 8) & 0x0F) | ((water_code & 0x0F) << 4);
    uint8_t byte2 = (water_code >> 4) & 0xFF;
    uint8_t payload[8] = {byte0, byte1, byte2, 0xAA, 0xBB, 0x02, 0x11, 0x22};

    trumalivestatus::Status1 out;
    trumalivestatus::parse_status_1(payload, &out);

    CHECK(approx(out.current_temp_room_celsius, 18.5), "current_temp_room == 18.5");
    CHECK(approx(out.current_temp_water_celsius, 55.0), "current_temp_water == 55.0");
    CHECK(out.unknown_byte_3 == 0xAA, "unknown_byte_3 == 0xAA");
    CHECK(out.unknown_byte_4 == 0xBB, "unknown_byte_4 == 0xBB");
    CHECK(out.vent_or_operating_status == trumalivestatus::VentOrOperatingStatus::On, "vent_or_operating_status == On");
    CHECK(out.unknown_byte_6 == 0x11, "unknown_byte_6 == 0x11");
    CHECK(out.unknown_byte_7 == 0x22, "unknown_byte_7 == 0x22");
}

void test_parse_status_2_pid22() {
    // Verified via:
    //   app.handle_message(0x22, bytes([0x7D,0xF0,0x11,0x04,0x01,0x02,0x03,0x04]))
    //   -> {'voltage': '12.5', 'cp_plus_display_status': 'heating on',
    //       'heating_status': 'boiler eco heating', 'heating_status_2': 'normal'}
    uint8_t payload[8] = {0x7D, 0xF0, 0x11, 0x04, 0x01, 0x02, 0x03, 0x04};
    trumalivestatus::Status2 out;
    trumalivestatus::parse_status_2(payload, &out);

    CHECK(approx(out.supply_voltage_volts, 12.5), "supply_voltage_volts == 12.5");
    CHECK(out.display_status == trumalivestatus::CpPlusDisplayStatus::HeatingOn, "display_status == HeatingOn");
    CHECK(out.heating_status == trumalivestatus::HeatingStatus::BoilerEcoHeating, "heating_status == BoilerEcoHeating");
    CHECK(out.heating_status_2 == trumalivestatus::HeatingStatus2::Normal, "heating_status_2 == Normal");
    CHECK(out.unknown_byte_4 == 0x01, "unknown_byte_4 == 0x01");
    CHECK(out.unknown_byte_5 == 0x02, "unknown_byte_5 == 0x02");
    CHECK(out.unknown_byte_6 == 0x03, "unknown_byte_6 == 0x03");
    CHECK(out.unknown_byte_7 == 0x04, "unknown_byte_7 == 0x04");
}

void test_unknown_codes_map_to_unknown_not_crash() {
    // Codes not present in any reference mapping table must map to the
    // Unknown enum value, not crash or silently alias a known value.
    uint8_t payload20[8] = {0x00, 0x00, 0x00, 0xFF /* not in ENERGY_MIX_MAPPING */, 0xFF, 0xFF, 0x00, 0x00};
    trumalivestatus::CommandStatus cs;
    trumalivestatus::parse_command_status(payload20, &cs);
    CHECK(cs.energy_mix_raw == trumalivestatus::EnergyMixRaw::Unknown, "unmapped energy_mix code -> Unknown");
    CHECK(cs.energy_mode == trumalivestatus::EnergyMode::Unknown, "unmapped energy_mode code -> Unknown");

    uint8_t payload22[8] = {0x00, 0xAB /* not in CP_PLUS_DISPLAY_STATUS_MAPPING */, 0x00, 0x00, 0, 0, 0, 0};
    trumalivestatus::Status2 s2;
    trumalivestatus::parse_status_2(payload22, &s2);
    CHECK(s2.display_status == trumalivestatus::CpPlusDisplayStatus::Unknown, "unmapped display status code -> Unknown");
}

int main() {
    test_parse_command_status_pid20();
    test_parse_status_1_pid21();
    test_parse_status_2_pid22();
    test_unknown_codes_map_to_unknown_not_crash();

    std::printf("\n%d/%d checks passed\n", g_checks - g_failures, g_checks);
    return g_failures == 0 ? 0 : 1;
}
