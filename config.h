#ifndef CB_KEY_CONFIG_H
#define CB_KEY_CONFIG_H
/* 1209:0001 is reserved for in-house testing (pid.codes/1209/0001).
 * Override BOTH IDs for units distributed outside the test lab. */
#ifndef USB_VID
#define USB_VID 0x1209
#endif
#ifndef USB_PID
#define USB_PID 0x0001
#endif
/* USB HID Usage Tables, Keyboard/Keypad page 0x07. Assign distinct
 * non-modifier keys. 0 is the release value; usages 1..3 are errors. */
#define LOGO_USAGE   0x68  /* F13, brand action in the host companion */
#define RECORD_USAGE 0x69  /* F14, host recorder start/stop */
#define AI_USAGE     0x6a  /* F15, host-configured AI shortcut */
#define KEYBOARD_USAGE_MAX 0x73
#define VALID_ACTION_USAGE(key) ((key) >= 0x04 && (key) <= KEYBOARD_USAGE_MAX)
#if !VALID_ACTION_USAGE(LOGO_USAGE) || !VALID_ACTION_USAGE(RECORD_USAGE) || !VALID_ACTION_USAGE(AI_USAGE)
#error "Each action requires a keyboard usage from 0x04 through 0x73"
#endif
#if (LOGO_USAGE) == (RECORD_USAGE) || (LOGO_USAGE) == (AI_USAGE) || (RECORD_USAGE) == (AI_USAGE)
#error "The three action usages must be distinct"
#endif
#undef VALID_ACTION_USAGE
#endif
