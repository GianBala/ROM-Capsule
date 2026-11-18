#pragma once
/* O idioma das mensagens do núcleo (as que a interface mostra ao usuário: veredito da ROM, erros da build, validação de pasta). 0 = português do Brasil (o padrão do núcleo, que é o
 * que os testes conferem), 1 = inglês. A interface liga o idioma que o usuário escolheu (o padrão do launcher é o inglês) com pkn_set_lang. */
extern int pkn_lang;
void pkn_set_lang(int lang);
#define PKN_T(pt, en) (pkn_lang == 1 ? (en) : (pt))
