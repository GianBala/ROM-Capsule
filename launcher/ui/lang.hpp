#pragma once
// O idioma da interface: inglês (o padrão) ou português do Brasil. Cada texto aparece no código com as duas versões lado a lado, T("português", "english"), então nenhuma tradução fica
// esquecida num arquivo à parte. Os textos que o núcleo gera (veredito da ROM, erros) seguem pkn_lang, ligado junto por set_lang.
#include <string>

enum class Lang { En = 0, Pt = 1 };
extern Lang g_lang;
inline const char *T(const char *pt, const char *en) { return g_lang == Lang::Pt ? pt : en; }
void set_lang(Lang l);                    // troca o idioma da interface e do núcleo
const char *lang_code(Lang l);           // "en" ou "pt-BR" (o que vai no launcher.ini)
Lang lang_from_code(const std::string &s);  // qualquer coisa que não seja "pt..." é o inglês
