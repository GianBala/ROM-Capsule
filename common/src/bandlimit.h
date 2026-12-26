#ifndef BANDLIMIT_H
#define BANDLIMIT_H

/* Som de um aparelho posto em 44,1 kHz sem chiado.
 *
 * Os canais dos consoles são escadas: ficam parados num valor e mudam de repente, em instantes que não são os das nossas amostras. Ler o valor a cada amostra (ou ligar
 * os pontos com retas) traz para dentro do que se ouve tudo o que passa de 22 kHz, e isso soa como um ruído de fundo que acompanha a música. Aqui cada mudança
 * entra espalhada por BAND_TAPS amostras, na fração exata em que aconteceu, com um filtro (seno cardinal com janela) que já tira o que não cabe. O atraso é de meia
 * janela, 0,7 ms. */

enum { BAND_TAPS = 64, BAND_PHASES = 64, BAND_RING = 128 };

typedef struct {
  float ring[2][BAND_RING]; /* o que falta sair de cada lado; começa em at */
  int at;
} Band;

/* Prepara o filtro, um só por programa. cut: a frequência de corte (-6 dB), em fração da metade da taxa de saída; a passagem ocupa 0,09 para cada lado. */
void band_init(double cut);

/* Soma v ao lado c (0 ou 1), `frac` de amostra (0 a 1) depois da última que saiu. Com degraus, quem chama acumula o que band_take devolve. */
void band_add(Band *b, int c, float v, float frac);

/* A próxima amostra dos dois lados. */
void band_take(Band *b, float out[2]);

#endif
