#pragma once

#include <string_view>

// The setup menu's texts. The English text is the key; without a translation it is shown as it is.
// tools/tests/test_menu_texts.py checks that every text has one in every language.
const char* Tr(const char* english);

// en, de, fr, it or es. Anything else is English and returns false.
bool SetTextLanguage(std::string_view code);
std::string_view TextLanguage();
