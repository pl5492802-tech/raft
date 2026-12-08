# Etapa 4 — Detritos flutuantes do oceano

Esta etapa transforma os recursos simples em objetos 3D reconhecíveis que aparecem espalhados ao redor da jangada:

- Caixas de carga com tábuas sobrepostas, travessas e reforços de metal escurecido.
- Barris com corpo abaulado, tampas circulares e duas cintas metálicas.
- Tábuas soltas com comprimentos e ângulos variados, incluindo veios escuros.
- Galão plástico e pequeno conjunto de folhas como recursos secundários.
- Movimento de deriva lateral e balanço vertical para acompanhar visualmente as ondas.
- Coleta remove o objeto do mar e adiciona madeira, plástico ou folhas ao inventário.

A geometria é construída no próprio código C e enviada à GPU Xenos; não depende de carregar arquivos externos durante a execução. A aparência usa cores por face e o shader de madeira já existente. Texturas PNG ainda não estão ligadas a esses objetos.

## Controles

- Analógico esquerdo: movimentar-se até os objetos próximos à borda.
- Analógico direito: olhar ao redor.
- A: coletar o objeto mais próximo.
- Y: comer folhas.
- B: beber água.
- Back: sair.

## Verificação

Os módulos de gameplay foram compilados e testados localmente. O build XSDK e o teste no Xbox 360 ainda precisam ser executados no ambiente do projeto/console.
