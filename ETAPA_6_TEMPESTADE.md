# Etapa 6 — mar de tempestade

## Implementado nesta etapa

- Ciclo gradual de intensidade de tempestade, sem troca brusca de estado.
- Ondas com maior amplitude, cristas secundárias e velocidade de propagação elevada durante o pico da tempestade.
- Equação compartilhada entre shader do mar e amostragem de altura/inclinação usada por objetos flutuantes.
- Jangada recebe deslocamento lateral de vento e continua acompanhando a inclinação do mar.
- Detritos aceleram e aumentam o balanço lateral conforme a intensidade da tempestade.
- Cor de limpeza do quadro escurece junto com a intensidade do tempo.

## Limitações desta entrega

- Chuva visível, relâmpagos e áudio de trovão ainda não foram adicionados; o projeto não possui sistema de partículas nem pipeline de áudio integrado nesta cena.
- O deslocamento do vento é uma simulação visual simples; não substitui controle físico de navegação.
- A aparência final precisa ser conferida no Xbox 360 com o shader compilado pelo XSDK.
