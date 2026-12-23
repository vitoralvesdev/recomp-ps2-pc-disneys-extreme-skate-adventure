// Ganchos nas duas funcoes do jogo que leem uma string letra por letra, para arabe, japones e chines:
//   FUN_0014ee40 (medir):    a0 = fonte, a1 = texto
//   FUN_0014f288 (desenhar): a0 = elemento de texto (+0x1C fonte, +0x20 texto)
// Antes da original a string e reescrita no lugar (DisneyMods::prepareText); depois volta ao que era.
// Em qualquer outro idioma o gancho so repassa a chamada.
//
// A funcao recompilada pode devolver o controle ao escalonador no meio de um laco e continuar depois por
// outra entrada. Por isso o "depois" nao e o retorno do C++: o $ra do jogo e trocado por um endereco
// proprio, que restaura a string e segue para o chamador verdadeiro.
#include "disc_overlay.h"

#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"

#include <cstdio>
#include <utility>
#include <vector>

namespace {

constexpr uint32_t kMeasure = 0x14ee40u;
constexpr uint32_t kDraw = 0x14f288u;
constexpr uint32_t kReturnHere = 0x000f0010u;  // abaixo do ELF (0x100000): nenhum codigo do jogo usa

PS2Runtime::RecompiledFunction g_measure = nullptr;
PS2Runtime::RecompiledFunction g_draw = nullptr;

struct Pending {
    uint32_t sp, ra;
    DisneyMods::TextPatch patch;
};
std::vector<Pending> g_pending;  // so a thread do EE chega aqui

void textDone(uint8_t* ram, R5900Context* context, PS2Runtime*)
{
    const uint32_t sp = getRegU32(context, 29);  // a original ja desfez o proprio quadro
    for (size_t i = g_pending.size(); i-- > 0;) {
        if (g_pending[i].sp != sp) continue;
        DisneyMods::restoreText(ram, g_pending[i].patch);
        const uint32_t ra = g_pending[i].ra;
        g_pending.erase(g_pending.begin() + static_cast<std::ptrdiff_t>(i));
        SET_GPR_U32(context, 31, ra);
        context->pc = ra;
        return;
    }
    std::fputs("[idiomas] retorno de texto sem chamada correspondente\n", stderr);
    context->pc = 0u;
}

uint32_t read32(const uint8_t* ram, uint32_t address)
{
    uint32_t v = 0;
    const uint32_t at = address & 0x01ffffffu;
    if (at + 4u <= PS2_RAM_SIZE) std::memcpy(&v, ram + at, 4);
    return v;
}

template <bool Drawing>
void textHook(uint8_t* ram, R5900Context* context, PS2Runtime* runtime)
{
    const PS2Runtime::RecompiledFunction original = Drawing ? g_draw : g_measure;
    const uint32_t entry = Drawing ? kDraw : kMeasure;
    if (context->pc == entry && getRegU32(context, 31) != kReturnHere) {
        const uint32_t a0 = getRegU32(context, 4);
        const uint32_t font = Drawing ? read32(ram, a0 + 0x1cu) : a0;
        const uint32_t text = Drawing ? read32(ram, a0 + 0x20u) : getRegU32(context, 5);
        DisneyMods::TextPatch patch;
        if (DisneyMods::prepareText(ram, font, text, Drawing, patch)) {
            g_pending.push_back({getRegU32(context, 29), getRegU32(context, 31), std::move(patch)});
            SET_GPR_U32(context, 31, kReturnHere);
        }
    }
    original(ram, context, runtime);
    if (context->pc == kReturnHere) textDone(ram, context, runtime);
}

} // namespace

void registerDisneyTextHooks(PS2Runtime& runtime)
{
    g_measure = runtime.lookupFunction(kMeasure);
    g_draw = runtime.lookupFunction(kDraw);
    if (!g_measure || !g_draw) {
        std::fputs("[idiomas] funcoes de texto nao encontradas; arabe, japones e chines ficam sem letras\n", stderr);
        return;
    }
    runtime.registerFunction(kReturnHere, &textDone);
    runtime.registerFunction(kMeasure, &textHook<false>);
    runtime.registerFunction(kDraw, &textHook<true>);
}
