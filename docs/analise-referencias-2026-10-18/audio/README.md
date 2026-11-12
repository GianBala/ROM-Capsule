# Som das cenas dos jogos (11/11/2026)

O som **nunca foi ouvido por uma pessoa**; estas ferramentas dão o que dá para medir e geram WAVs para alguém ouvir.

Fluxo (Windows, MSYS2 MINGW64; no Linux é o mesmo sem as bibliotecas do Windows):

1. Compile os gravadores do nosso motor a partir de `docs/revisao-fidelidade-2026-10-18/aud_ours.c` (Game Boy, Color e GBA, com `-DSYS_GBA` para o GBA) e de `aud_nds.c` (DS), como `aud_gb`, `aud_gbc`, `aud_gba` e `aud_nds`. Troque o `"/tmp/aud_ours.sav"` (e o do `aud_nds`) por um caminho relativo: um `/tmp` fixo não existe no Windows. Cada instância precisa de **uma pasta de trabalho própria** (o save tem trava).
2. Grave 1.800 quadros de cada jogo com o roteiro das capturas (`--press 300:start:5 --press 500:a:5 --press 800:a:5 --press 1000:start:5`) no nosso motor e na referência (`mref --audio` e `mref_ds --audio`; o mGBA imprime `AUDIO_RATE`, o melonDS entrega 48.000 Hz).
3. `audio_metrics.py NOSSO.raw SAIDA.wav` grava o WAV (s16 estéreo, 44.100 Hz) e imprime pico, quantos amostras estão no limite (corte), DC, maior salto entre amostras (proxy de estalo), RMS e fração de silêncio.
4. `aud_hp.py PASTA Jogo...` dá a razão de RMS **com o mesmo passa-altas de 28 Hz nos dois lados** (o guia exige; sem ele o DC do mGBA no GBA deixa o nosso 15% "mais baixo") e por banda (28 a 250 Hz, 250 a 2 kHz, 2 a 8 kHz, 8 a 20 kHz). Precisa de `numpy`.
5. `docs/revisao-fidelidade-2026-10-18/aud_cmp.py NOSSO.raw REF.raw TAXA 60` dá a correlação do envelope e do espectro.

6. `aud_wavcmp.py build/wav` compara, por jogo, o WAV nosso com o da referência: razão de RMS, correlação do envelope (50 ms, melhor deslocamento) e do espectro em 24 bandas (janelas de 0,5 s). Em 12/11/2026, nos 20 jogos: envelope de 0,91 a 0,99 e espectro médio de 0,85 a 0,996; só mede, não substitui ouvir.

Resultados de 11/11/2026 em [conformidade-2026-11-11.md](../../conformidade-2026-11-11.md).
