# Etapa 11 — menu de pausa com a arte nova

- Start abre o menu em tela cheia (`assets/menu_pause.png`, embutido em `src3d/menu_image.h`, 1280x720).
- Setas douradas marcam o botão escolhido. Cima/Baixo navega, A confirma, B ou Start continuam o jogo.
- Configurações usa a segunda arte (`assets/settings_menu.png`, sem os sliders originais; eles são desenhados pelo jogo):
  volume geral, música, efeitos sonoros (esquerda/direita, 5% por passo, segurando repete), inverter eixo Y, inverter eixo X (chaves), Voltar.
- Só o trovão existe como som, então o volume dele = geral x efeitos (padrão 80%/80% = nível de antes). O slider de música fica guardado, sem efeito até haver música.
- Idioma aparece só na arte (só existe Português), sem seleção.
- O jogo começa direto na jangada; B voltou a só beber água (antes também abria o menu).
- Novos shaders `ui.vert`/`ui.frag`, adicionados à mesma chamada `xsdk_add_shaders` do CMake.
- Para trocar a arte: `python3 tools/make_menu_image.py nova.png src3d/menu_image.h menu` (ou `settings` para a tela de configurações). Se mudar a posição dos botões, ajuste `menu_buttons` em `main.c`.

Verificado: shaders compilam com o compilador Xenos do XSDK; `main.c` compila sem avisos contra os cabeçalhos do XSDK; a decodificação da imagem foi comparada pixel a pixel. Não testado no console.
