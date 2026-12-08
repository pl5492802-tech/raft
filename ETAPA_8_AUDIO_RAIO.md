# Etapa 8 — trovão reproduzido e raio visível

## Alterações
- Integrado módulo de áudio XAudio2 para reproduzir o WAV de trovão quando começa um clarão forte, com intervalo mínimo entre eventos.
- WAV PCM mono (22,05 kHz, 16-bit) incorporado como recurso compilável; não depende de caminho de arquivo em runtime.
- Adicionados raios ramificados em geometria procedural, desenhados no céu durante o clarão.
- Clarão do céu já existente sincronizado com a janela de visibilidade do raio e o disparo sonoro.

## Limitações de validação
O ambiente desta sessão não contém o compilador/toolchain XDK para confirmar a compilação XEX nem testar o áudio no console. O backend usa a API XAudio2 do XDK; se a instalação XSDK usada no GitHub não disponibilizar `xaudio2.h`/`XAudio2`, será necessário ajustar o adaptador à versão instalada. O resultado precisa de teste auditivo no Xbox 360.
