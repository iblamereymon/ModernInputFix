# ModernInputFix — relatório técnico da preparação

29/11/2026. A etapa de preparação foi concluída com o Core original preservado. O pacote contém os seis
documentos técnicos principais em inglês, testes fundamentais, CI preparada, código original e referência Git.
A compilação e os testes reais no Windows/GTA permanecem pendentes; não foi produzido um novo ASI.

## O que foi verificado

O ZIP informa o commit `9daf019bce179c82b39208af2da0ed8e9458e1dd`; version.h e changelog declaram 1.0.7.
Foram lidos todos os arquivos do projeto, incluindo MinHook/HDE. Há uma cópia byte a byte do ZIP e hashes
dos 36 arquivos, além de uma tag local do snapshot. A tag não equivale ao histórico autenticado do upstream.
O código em src/, vendor/, a solução e a licença continuam idênticos à referência.

Os testes incluem o raw_input.cpp original e substituem somente as APIs Windows por simulações determinísticas.
A caracterização e a conservação dos eixos passaram em 952.500 relatórios sintéticos, sete grupos equivalentes
a 125–8.000 Hz durante 60 segundos virtuais cada, com oito consumidores em sequência. Isso não representa
hardware real, concorrência de threads, 60 segundos de relógio, desempenho no GTA ou latência mouse-to-photon.

## Problemas reproduzidos e riscos

| Caso | Resultado |
| --- | --- |
| A01 Snapshot X/Y | Um relatório diagonal pode ser dividido entre duas leituras, embora os totais se conservem |
| A02 Reset dos botões | Reset limpa latch/movimento, mas mantém botão pressionado |
| A03 Reutilização de slot | Produtor já em andamento pode escrever no slot de um novo consumidor |
| A04 Overflow | Acumulador de 32 bits pode inverter o sinal no limite aritmético |
| A05 Notificação | Segundo dispositivo substitui o handle global do primeiro |
| A06 Inicialização | Falha inicial consome a flag e impede nova tentativa |
| A07 Perda de foco | Soltar botão em segundo plano pode deixar estado pressionado após readquirir |

Esses sete testes de aceitação estão **vermelhos**, com reproduções controladas, e não foram corrigidos
nesta fase. O runner reconhece defeitos conhecidos para verificar a referência; isso não significa
aceitação do plugin. O AUDIT registra 25 achados com severidade e nível de evidência; não foi demonstrado
exploit crítico, vazamento crescente ou use-after-free real.

Outros problemas comprováveis no fonte: retorno de ativação do MinHook ignorado, validação incompleta do
formato DirectInput, modo buffered reconstruído a partir de estados agregados e exposição de interfaces
ANSI/Unicode sem adaptação de strings. Deadlock com plugins, uso de handle após fechamento, loader lock,
limpeza de WM_INPUT e conflitos de overlays têm cenários/riscos descritos, sem inventar reprodução no Windows.
A distribuição original também não inclui os textos completos das licenças; futuras versões devem incluí-los.

## Compilação e CI

As tentativas de Release e Debug Win32 pararam porque MSBuild/MSVC/Windows SDK não estão instalados.
Portanto, não existem resultados de compilação ASI ou lista de warnings nativos a declarar. O harness local
compilou com GCC 14.2 usando Wall/Wextra/Werror, sem diagnósticos na execução final.
A CI preparada usa Windows 2022 para compilar o ZIP intacto e a árvore de desenvolvimento nas duas
configurações, executar análise estática/testes e gerar hashes. Ela ainda não rodou no GitHub. A publicação
automática herdada foi retirada da árvore ativa para não lançar um binário original com identidade nova.

## Estratégia e próxima aprovação

Recomendação: primeiro executar baseline nativo e corrigir inicialização/coordenação; depois snapshots,
slots e notificações; então contratos COM/fallback, foco/botões/hot plug; só depois comparar processamento
em lote. DPI e câmera dependem de evidência por versão/modo. Os endereços fornecidos são pistas, sem validação.
Não há multiplicação de movimento por escala Windows, FPS, delta time ou proporção de tela implementada.

Antes de instalar uma futura versão do ModernInputFix, remover o HighPollingRateFix original para evitar
hooks duplicados. Nenhuma compatibilidade universal com SA-MP/open.mp, mods ou anticheats foi declarada.

A aprovação solicitada é para iniciar a etapa comportamental P1 do IMPLEMENTATION_PLAN, seguindo testes
pequenos e verificáveis. Até essa aprovação, nenhuma alteração comportamental será iniciada.
