# Etapa 7 — chuva, relâmpagos e trovão

## Implementado nesta etapa
- Chuva visível por meio de 420 gotas em geometria procedural, acompanhando a câmera e acelerando conforme a intensidade da tempestade.
- Gotas com traços diagonais para sugerir vento e chuva inclinada.
- Clarões breves no céu em momentos de tempestade.
- Efeito sonoro de trovão sintetizado em `audio_thunder.wav` (PCM mono, 22.05 kHz, 16-bit, 3.2 s).

## Limitação de integração de áudio
O executável ainda não reproduz o WAV. O projeto XSDK atual não tem um módulo de áudio nem uma API de reprodução ligada ao loop principal; ligar uma chamada não verificada poderia quebrar a compilação. O arquivo de trovão está incluído como recurso pronto para a etapa de integração com a API de áudio disponível no ambiente XSDK.

## Validação
O código foi editado e revisado estaticamente nesta etapa. Não foi possível executar a compilação XSDK nem testar no Xbox 360 nesta sessão. O relâmpago atual é um clarão de céu; o raio ramificado visível e a iluminação dinâmica sobre os objetos ainda precisam de implementação.
