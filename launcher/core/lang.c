#include "lang.h"

int pkn_lang = 0;

void pkn_set_lang(int lang) { pkn_lang = lang == 1 ? 1 : 0; }
