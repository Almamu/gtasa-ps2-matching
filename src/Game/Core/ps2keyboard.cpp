// The PC keyboard isn't read on Android.
#include "PS2Keyboard.h"

CPCKeyboard PS2Keyboard;

// Retail PS2 leaves these keyboard queries disabled (script commands 1845 and 1846).
bool8 CPCKeyboard::GetKeyJustDown(uint16 key_code, uint8 use_mode, char *usage)
{
    return false;
}

bool8 CPCKeyboard::GetKeyDown(uint16 key_code, uint8 use_mode, char *usage)
{
    return false;
}

u_char CPCKeyboard::GetCurrentKeyPressed(uint8 use_mode)
{
    return 0;
}

u_char CPCKeyboard::KeyToAscii(u_char keyboardKey, int shift, int numLock)
{
    return 0;
}
