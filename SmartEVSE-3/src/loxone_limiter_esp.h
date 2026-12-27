#pragma once
#include <stdint.h>
#if defined(LOXONE_LIMITER_TEST)
// Cross-task lease interface; never starts charging, changes authorization or switches a contactor.
uint16_t loxoneLeaseLimit();
#if defined(LOXONE_COMPLETE)
struct LoxoneRequest { uint16_t currentDA; uint32_t cardEvent; bool cardAllowed; bool leaseFresh; uint8_t phase; };
LoxoneRequest loxoneRequestSnapshot();
// Only called on physical RFID read, not REST-injected UID.
void loxoneTagSeen(const uint8_t uid[8], bool revokeLease);
void loxoneTagClear();
bool loxoneOcppAllowed();
uint8_t loxonePlannedPhases();

#endif
void loxoneMeterSeen(uint8_t type, uint8_t address);
bool loxoneMeterFresh(uint8_t type, uint8_t address);
#endif
