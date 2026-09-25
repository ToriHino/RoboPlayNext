/*
 * Generic device finder routine
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>

// Test function to be implemented by the client
typedef bool (*slot_test_func_t)(uint8_t slot_id);

// Execute test_func in all primary and expanded slots
bool find_device_in_slots(slot_test_func_t test_func);