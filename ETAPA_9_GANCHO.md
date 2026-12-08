# Etapa 9 — gancho, corda e coleta

Nesta etapa foi adicionada uma primeira implementação de gancho ao loop de gameplay:

- Aperte **X** para lançar o gancho na direção da câmera.
- O gancho tem velocidade inicial, gravidade e tempo máximo de voo.
- A corda é desenhada como geometria 3D entre a câmera/mão aproximada e o gancho.
- Ao tocar um item dentro do alcance, ele é coletado e o inventário é atualizado.
- O gancho termina o voo ao tocar a superfície da água ou atingir o tempo máximo.

Os testes portáveis de gameplay e ondas passaram. O build XEX ainda precisa ser executado no GitHub Actions e testado no Xbox 360; não foi possível validar a renderização/colisão no console nesta sessão.
