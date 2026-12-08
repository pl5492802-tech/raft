# Etapa 10 — braço em primeira pessoa e gancho na mão

- O gancho agora fica visível na mão direita mesmo quando não está sendo lançado.
- Foram adicionados segmentos 3D de manga, antebraço e mão, posicionados relativos à câmera.
- Ao apertar X, o braço avança durante uma animação curta e o gancho sai da mão com velocidade e gravidade.
- Durante o voo, a corda aparece como vários segmentos 3D com uma pequena curvatura; o gancho mantém a lógica de coleta existente.
- O mesh do braço/gancho é enviado para a GPU e desenhado na cena, em vez de apenas ser gerado em memória.

## Validação

Os testes portáveis de gameplay e ondas passaram. A compilação XEX e a aparência em execução no Xbox 360 não foram verificadas neste ambiente; o projeto depende do XSDK configurado no workflow do GitHub.
