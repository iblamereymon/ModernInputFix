> Historical snapshot. Current 0.3.0-dev status: [FINAL_REVIEW_PT-BR](FINAL_REVIEW_PT-BR.md), [FEATURE_STATUS](FEATURE_STATUS.md) and [TEST_PLAN](TEST_PLAN.md). Earlier results below remain attached to their original source/build.

# Revisão do projeto — ModernInputFix 0.2.0-dev

A revisão comparou o fonte entregue em 0.1.0-dev com o projeto mestre, investigou as seis falhas
já reproduzidas e corrigiu o Core em etapas verificáveis. O resultado inclui fonte atualizado,
novo ASI Windows x86 Release, testes, logs, histórico e mapa das funcionalidades pendentes.

## Correções realizadas

- **Eixos X/Y:** cada relatório e cada leitura usam uma transação por consumidor, evitando
  separar artificialmente um movimento diagonal entre duas leituras concorrentes.
- **Slots:** inicialização, captura, reset e liberação compartilham a mesma sincronização;
  um produtor em andamento termina antes da reutilização, e o estado anterior é apagado.
- **Overflow:** acumuladores internos passaram a 64 bits. O retorno DirectInput continua LONG;
  o excedente é preservado para leituras seguintes. O limite finito de 64 bits satura com
  diagnóstico, em vez de inverter silenciosamente o movimento.
- **Botões e foco observado:** reset limpa tanto botões mantidos quanto o latch; ao observar
  entrada em segundo plano, a captura limpa movimento/botões e reinicia a referência absoluta.
- **Notificações:** cada consumidor possui uma cópia segura do seu handle. Remover um
  dispositivo não apaga a notificação de outro. Falhas de duplicação/limpeza preservam a
  propriedade dos recursos e impedem crescimento ilimitado em tentativas repetidas.
- **Proxy DirectInput:** retorno do dispositivo original é verificado antes da publicação;
  alteração de evento com proxy adquirido retorna DIERR_ACQUIRED, e falha posterior restaura
  a seleção anterior do dispositivo original.
- **WM_INPUT:** limpeza padrão obrigatória é chamada após a leitura de mensagens de foreground;
  tamanho completo do pacote é validado e cada drenagem tem limite de 256 mensagens.
- **Compatibilidade do fonte:** namespace interno do relógio foi renomeado para evitar conflito
  com `clock()` da CRT; falha do QPC deixa de ignorar a verificação de foreground.

Os seis problemas A01/A02/A03/A04/A05/A07 deixaram de ser KNOWN_RED. O runner agora exige
sucesso de todos os casos e não considera falhas conhecidas como aprovação.

## Verificação

Passaram 29 casos do Core, 19 cenários P1 e três programas de integridade, incluindo 40.000
relatórios diagonais com quatro consumidores em threads reais do host. A conservação sintética
também cobre 952.500 relatórios em sete frequências nominais e oito consumidores sequenciais.
Cinco mutações deliberadas de bugs foram rejeitadas pelos testes. CTest passou seus seis grupos.

ASan/UBSan e ThreadSanitizer passaram nos escopos registrados. O LeakSanitizer não pôde validar
vazamentos porque o tracing/ptrace do ambiente provoca falha da ferramenta; as tentativas reais
estão nos logs. Os testes de propriedade de eventos verificam retorno a zero dos handles
modelados, inclusive após falhas simuladas. Isso não prova ausência de vazamentos no GTA.

O projeto foi realmente recompilado em Release para Windows x86 com CMake/C++17/MinGW-w64,
sem erros ou warnings no build limpo final. O novo arquivo foi verificado como DLL PE32/i386,
com recursos, entry point, relocações, ASLR/NX e dependências. O smoke de entrada com headers e
objetos Windows reais foi compilado, porém não executado. GTA, SA-MP, open.mp e hardware físico
não foram executados neste ambiente.

## O que ainda falta

A matriz completa está em [FEATURE_STATUS.md](FEATURE_STATUS.md). Continuam pendentes:
GetRawInputBuffer e comparação no WOW64; SensFix X/Y; correções comprovadas por FPS/aspecto;
DPI Awareness seguro; identificação das versões do executável; hot plug e estados por mouse
físico; contratos completos de COM A/W/formatos/buffering; concorrência dos dados legados do
cursor; foco/clipping/overlays e a matriz de compatibilidade real.

A sincronização SRW foi escolhida pela simplicidade e segurança de estado. Pode haver contenção
e não existe garantia de espera limitada; o custo e o P99 precisam ser medidos no Windows x86.
O limite de mensagens também não garante um prazo de agendamento do Windows. Não foram
anunciados ganhos de FPS, latência física, compatibilidade universal ou segurança de anticheat.

Esta continua sendo uma **build de desenvolvimento**, com melhorias verificadas no fonte e
compilação real. Remova o HighPollingRateFix original antes de instalar o ASI/INI atualizado.
Licença MIT, créditos de sonochiwa e licenças das dependências foram preservados.

Detalhes por arquivo, causa raiz, estratégia, riscos e evidências:
[REVIEW_REPORT.md](REVIEW_REPORT.md). Plano: [REVIEW_IMPLEMENTATION_PLAN.md](REVIEW_IMPLEMENTATION_PLAN.md).
