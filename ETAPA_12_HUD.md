# Etapa 12 — lobby + HUD de sobrevivência

- Lobby como tela inicial (veja `LOBBY_INTEGRATION.md`).
- HUD no jogo (`hud_draw` em `main.c`), feito com os shaders `ui.vert`/`ui.frag`:
  - Canto inferior esquerdo: barras de sede (azul), fome (amarelo) e vida (vermelho), 0–100%, com ícones (gota, coxa, coração).
  - Embaixo ao centro: hotbar de 8 espaços. Espaço 1 = gancho (selecionado, X lança); espaços 2–4 = madeira, plástico e folhas, aparecem ao coletar e mostram a quantidade.
  - Centro da tela: mira (anel com ponto).
- O HUD some quando um menu (lobby/pausa/configurações) está aberto.
- Não compilado/testado no console (sem XSDK aqui).

## Gancho novo
- Na mão: cabo de madeira em pé com corda enrolada e cabeça de ferro grande curvada para a esquerda (`add_iron_hook` em `main.c`).
- Arremessado: haste de madeira com a mesma cabeça de ferro presa à corda.
- É geometria 3D simples (sem textura); `HOOK_VERTICES` subiu para 1024. Não testado no console.

## Mar azul
- `raft.frag`: água em azul oceano (fundo 0.015/0.20/0.46, claro 0.06/0.46/0.80), menos listras e reflexo azul-claro no horizonte (antes era verde-azulado escuro).

## Inventário (botão Back)
- Back abre/fecha o painel "Inventário" (5 x 4 espaços, abas à esquerda) por cima da jangada; o jogo fica pausado. D-pad move o cursor dourado; B, Back ou Start fecham.
- Mostra madeira, folhas e plástico com a quantidade, e o gancho no espaço 5. Corda e sucata da arte ainda não existem no jogo.
- A hotbar agora tem 10 espaços (gancho no 1º).
- `INPUT_GAMEPAD_BACK` tem um valor padrão (0x0020) caso o XSDK não o defina. Não testado no console.

## Menu JOGAR
- No lobby, JOGAR abre a tela com a arte `assets/play_menu.png` (CARREGAR JANGADA / CRIAR JANGADA / VOLTAR). O brilho que vinha na arte foi removido (`tools/make_play.py`) e o contorno dourado é desenhado pelo jogo no botão escolhido.
- Cima/Baixo navega, A confirma, B volta ao lobby.
  - CRIAR JANGADA: reinicia o estado e entra na jangada.
  - CARREGAR JANGADA: mostra "Nenhuma jangada salva ainda" (o jogo ainda não tem salvamento).
  - VOLTAR: retorna ao lobby.
- Posições dos botões em `play_buttons` (`main.c`). Não testado no console.
