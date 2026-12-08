# Etapa 5 — integração do mar, jangada e detritos

## O que mudou

- A água do shader e o código de física usam a mesma equação de onda e os mesmos gradientes.
- A jangada inteira (convés, vigas, baú e barril preso ao convés) sobe e inclina como um corpo rígido. As ilhas, o sol e as nuvens do horizonte não são movidos junto.
- A câmera em primeira pessoa acompanha a altura da jangada, com inclinação suave de pitch e roll.
- Cada caixa, barril, conjunto de tábuas, galão e folhas calcula a altura da onda na própria posição e inclina com a superfície. Uma oscilação secundária discreta evita que todos os objetos pareçam rigidamente presos.
- O tubarão permanece abaixo da superfície animada.
- A coleta e o inventário existentes continuam conectados ao gameplay.

## Verificações feitas

- Módulos C portáveis compilados com `-std=c17 -Wall -Wextra -Werror`.
- Teste de gameplay: coleta, inventário, fome, sede, comer e beber.
- Teste de ondas: altura, inclinação, normal, atualização da malha e liberação de memória.
- `main.c` passou em verificação de sintaxe usando declarações temporárias compatíveis com as chamadas XSDK usadas pelo projeto.
- Simulação local de inicialização e um quadro: 55.296 vértices de água, 4.392 da jangada, 591 do tubarão e 5.922 de detritos.

## Limites da verificação

A simulação temporária não substitui o compilador XSDK nem o teste no Xbox 360. O shader precisa ser compilado no workflow do XSDK e o `.xex` precisa ser executado no console para validar desempenho e aparência reais.
