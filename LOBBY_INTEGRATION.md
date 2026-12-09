# Lobby (tela inicial) — Raft 360

O jogo agora abre no lobby com a arte aprovada (`assets/lobby_menu_online.png`, original 1402x1122).

- A arte foi recortada para 16:9 (1280x720) em `assets/lobby_menu.png`, com todos os botões escuros; o selo "A SELECIONAR" e "VERSÃO 1.0" foram reposicionados.
- `assets/lobby_hi.png` guarda os 4 botões na versão azul (destaque). O botão escolhido recebe essa tira por cima.
- Cima/Baixo navega, A confirma:
  - JOGAR: entra na jangada.
  - ONLINE: mostra "ONLINE ainda não disponível nesta versão" (falta o backend multiplayer).
  - CONFIGURAÇÕES: abre a tela de configurações; B ou Voltar retorna ao lobby.
  - SAIR DO JOGO: fecha o jogo.
- Start durante o jogo continua abrindo o menu de pausa.
- Para trocar a arte: `python3 tools/make_lobby.py nova_imagem.png`, depois
  `python3 tools/make_menu_image.py assets/lobby_menu.png src3d/lobby_image.h lobby` e
  `python3 tools/make_menu_image.py assets/lobby_hi.png src3d/lobby_hi_image.h lobby_hi 320 368`.
  Se as posições dos botões mudarem, ajuste `lobby_buttons` em `main.c`.

Não compilado/testado aqui (sem o XSDK); a decodificação das imagens embutidas foi conferida pixel a pixel.
