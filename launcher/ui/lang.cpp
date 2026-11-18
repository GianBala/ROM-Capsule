#include "lang.hpp"

#include "core.hpp"
extern "C" {
#include "../core/lang.h"
}

Lang g_lang = Lang::En;

void set_lang(Lang l) {
  g_lang = l;
  pkn_set_lang(l == Lang::En ? 1 : 0);
}

const char *lang_code(Lang l) { return l == Lang::Pt ? "pt-BR" : "en"; }

Lang lang_from_code(const std::string &s) { return (s.size() >= 2 && (s[0] == 'p' || s[0] == 'P') && (s[1] == 't' || s[1] == 'T')) ? Lang::Pt : Lang::En; }
