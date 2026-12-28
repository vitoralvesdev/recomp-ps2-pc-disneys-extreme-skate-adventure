#pragma once

class GS;

namespace DisneyIcons {

// Passa a vigiar as texturas enviadas ao GS e troca o atlas de botoes pelo estilo atual.
void attachToGs();
// Depois de uma troca de aparelho: regrava o atlas que ja estava na VRAM. Barato quando nada mudou.
void refreshGs(GS& gs);

} // namespace DisneyIcons
