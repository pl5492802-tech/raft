# Etapa 3 — coleta e sobrevivência

## Implementado
- 12 itens flutuantes espalhados ao redor da jangada: madeira, plástico e folhas.
- O item desaparece quando coletado e não pode ser coletado novamente.
- Inventário de recursos mantido durante a partida.
- Fome e sede diminuem com o tempo; se qualquer uma chegar a zero, a saúde começa a cair.
- Folhas recuperam fome; plástico é consumido como recipiente de água para recuperar sede.
- Ações por borda de botão (um único consumo/coleta por pressionamento, sem repetir enquanto segura).

## Teste local
O módulo portátil `src3d/gameplay.c` foi compilado com `-std=c17 -Wall -Wextra -Werror` e passou no teste `tests/test_gameplay.c` (coleta, inventário, fome, sede, comer e beber).

## Limites desta etapa
Os valores do inventário e os avisos de consumo são enviados ao log de depuração do XSDK. Ainda não há HUD desenhado na tela, crafting, ferramentas, expansão da jangada, comida/água animada, nem combate funcional com o tubarão. O projeto ainda precisa ser compilado pelo GitHub Actions com o toolchain XSDK e testado no Xbox 360 real.
