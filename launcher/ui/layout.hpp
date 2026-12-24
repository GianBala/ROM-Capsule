#pragma once
// O que view.cpp e view_transfer.cpp usam para montar a tela: espaço, texto corrido e a moldura dos diálogos.
#include "imgui.h"

void Gap(float px);
void Para(const char *text, float px, ImU32 col, ImFont *f = nullptr);  // texto corrido com quebra de linha, que avança o cursor
bool begin_modal(const char *id, float w, bool *open_now);
void end_modal();
void modal_head(const char *title);
