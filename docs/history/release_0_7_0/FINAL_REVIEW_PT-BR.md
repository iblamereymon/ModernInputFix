# ModernInputFix 0.7.0-dev — revisão final

## Resultado

**Entrega parcial funcional e experimental.** Há um ASI Release novo e um Debug novo, compilados do código atualizado.
Foram implementadas melhorias efetivas de Buffered Raw Input, SensFix por rotina e overhead do pipeline.
Não foi concluída a aceitação integral das cinco funcionalidades: não há novo patch temporal de câmera nem novo patch de aspect ratio.
Nos dois caminhos reconstruídos, a fórmula do mouse já é independente de timestep e aspect em contexto equivalente;
os demais modos ainda não foram suficientemente reconstruídos/validados para justificar uma correção.
Não se criou multiplicador artificial, endereço inventado ou configuração sem implementação.

## Funcionalidades e validação

| Funcionalidade | Entrega | Evidência | Limitação |
|---|---|---|---|
| Advanced Buffered Raw Input | Crescimento reutilizável 4–64 KiB em capacidade insuficiente, orçamento adaptativo 4/8/16 lotes, alvo de 250/1000 us entre lotes e progresso de controle | Testes do código de captura, x86/WOW64, crescimento, overflow, sufixo inválido, falha após prefixo e conservação | APIs/ABI reais, hardware 8 kHz e estabilidade Windows não validados |
| Advanced SensFix X/Y | Células float por rotina, multiplicadores independentes, referência não cumulativa, transações por ponto, duas normalizações angulares condicionais | Fórmulas reconstruídas, HDE32 real em fixtures e testes da transação de memória | Ativação dos pontos e ganho real dentro do jogo não verificados; três caminhos continuam apenas escalares |
| Input Latency Optimization | Máscara de assinantes evita locks de notificação sem evento, acumuladores em linhas separadas, cache do último dispositivo, drenagem adaptativa | Teste direto de zero locks sem assinante, comparação sintética de cinco versões e microbenchmark de lookup | Resultados de tempo mistos; nenhuma redução geral de latência nativa ou aumento de FPS comprovados |
| Frame-Independent Sensitivity | Conservação por consumidor e fixtures da fórmula em 11 cadências | 77 integrações de captura/consumo, além das combinações matemáticas | Sem novo patch temporal; modos não reconstruídos, FPS variável e agendamento real pendentes |
| Aspect Ratio Sensitivity Fix | Análise de projeção/base FOV e fixtures de seis proporções | Fórmulas e referências clássicas de widescreen | Sem novo patch de aspect; resoluções/viewports/modos externos reais pendentes |

## Arquitetura e problemas corrigidos

- O evento WM_INPUT retirado da fila continua sendo lido individualmente antes do default processing; lotes só drenam os demais eventos.
- Buffer cresce apenas em ERROR_INSUFFICIENT_BUFFER, com limite/alinhamento/cuidado WOW64, sem alocar por relatório.
- Cada lote concluído é disponibilizado sem aguardar outro; uma API de lote com falha muda para leitura Raw individual sem repetir prefixos já publicados.
- Um lote já removido e malformado não tem recuperação fictícia: publica zero desse lote, acusa falha e preserva acumulados anteriores.
- O orçamento de lotes aumenta sob backlog, respeita um alvo temporal e dá oportunidade a timer/hotplug. Não é garantia de deadline em tempo real.
- Cache do dispositivo repetido preserva os índices; remoção invalida o cache, evitando alias com a reutilização do slot.
- A máscara de assinantes é atualizada sob o lock de ciclo de vida; eventos não são usados depois de fechados.
- Os cinco pontos de câmera agora são planejados/instalados separadamente. Uma edição externa em um ponto não impede os demais.
- X/Y normalizados usam a referência original e o coeficiente específico dos dois caminhos reconstruídos; não alteram counts, UI, gamepad, FOV ou CTimer.
- Reconhecimento de coeficientes é uma guarda local conservadora, não uma execução simbólica completa. Código modificado fora desse contrato pode escapar da detecção.
- O simulador de PeekMessage dos testes consumia WM_INPUT ao consultar outro tipo de mensagem; foi corrigido e ganhou regressão própria.
- O build incremental de recursos podia manter a versão anterior apesar de version.h novo. CMake agora explicita essa dependência; os dois PEs finais têm 0.7.0.0.
- Histograma opcional ganhou P99.9 com indicação de disponibilidade a partir de 1000 amostras; LogLatencyStatistics funciona separadamente das estatísticas gerais.

## Testes realmente executados

- CTest completo: **12/12 suítes aprovadas**; suites de mutação/regressão preexistentes preservadas.
- **137 cenários registrados nos JSONs principais**, mais verificações adicionais de câmera/clock/performance e mutações.
- Depois da mudança no histograma compartilhado, as suítes advanced e 0.7 foram executadas novamente: **2/2 aprovadas**.
- Testes novos cobrem guardas HDE32, operandos externos/ambíguos, instrução embutida, alvo truncado, buffer, cache, notificações, matemática e integração.
- ASan+UBSan: nove cenários novos compilados/executados, mais teste P99.9 e três programas de integridade aprovados.
- TSan: três programas de integridade/concor­rência aprovados, incluindo 40.000 relatórios diagonais e quatro consumidores concorrentes.
- LeakSanitizer não conseguiu executar sob ptrace. A tentativa original está registrada; ASan/UBSan foram executados com detect_leaks=0.
- Apenas o harness de operandos exclui o sanitizer de alinhamento para o decoder x86 HDE existente. Não houve modificação do vendor.
- Verificador PE: nove testes adversariais aprovados contra o binário novo.
- Não foram executados testes nativos Windows, carregamento de ASI, GTA, SA-MP/open.mp, ETW, mouse físico ou mouse-to-photon.

Os logs iniciais com falhas são mantidos como histórico: o filtro do simulador e o recurso de versão foram corrigidos;
a limitação do LSan permanece explicitamente aberta. Os arquivos com final/PE final e JSONs atuais são a evidência de entrega.

## Desempenho

A comparação recompilou 1.0.7/0.4/0.5/0.6/0.7 nas mesmas condições sintéticas.
No workload de 8000 relatórios, iterações da fila passaram de 2121 para 808 em 101 amostras;
chamadas individuais modeladas passaram de 2020 para 707. Não são chamadas medidas no Windows real.
O tempo médio queued passou de 48,558 para 47,469 ns/relatório nesse cenário, mas captura direta e queued 4000 pioraram.
Portanto, não se afirma ganho universal nem redução comprovada de input lag.
No microbenchmark do dispositivo repetido no slot 63, mediana passou de 35,731 para 8,708 ns/relatório;
com um dispositivo passou de 7,995 para 8,482. Isso delimita o benefício e o custo do cache.
Metodologia, tabelas completas, percentis e limitações estão em BENCHMARKS.md.

## Configuração e compatibilidade

O perfil normal mantém Sensitivity e BufferedInput desativados; o perfil testing ativa ambos com diagnósticos.
Apenas opções funcionais são entregues. Não existem FrameIndependentSensitivity/AspectRatioFix fictícios.
Consulte docs/CONFIGURATION.md para as 26 opções e suas interações.
O ModernInputFix substitui o HighPollingRateFix original: não carregar ambos.
SilentPatch e correções externas são tratados por guardas locais/ownership, mas a combinação real não é certificada.
O caminho de fallback suspende os patches de sensibilidade até reiniciar; não desativa o Core por falha isolada de câmera.
Nenhuma detecção de versão/hash do GTA, tabela de outras versões, telemetria externa ou alteração indevida de combate foi adicionada.

## Compilação e pacote

Release e Debug compilados com CMake 3.31.6, MinGW-w64 GCC 14-posix, Windows x86.
Código próprio compilado com -Wall -Wextra -Wpedantic -Werror: nenhum warning/erro no build final.
PE32 DLL Intel i386, ASLR, DEP/NX, relocations e recursos de versão confirmados.
Imports: KERNEL32.dll, msvcrt.dll e USER32.dll; sem DLL adicional de GCC exigida.
O ASI anterior não foi reutilizado. Hashes do binário novo e do arquivo-base constam em BUILD_PROVENANCE.json e SHA256SUMS.
Os fontes completos, snapshots de benchmark, scripts, testes, logs e referências estão incluídos.
Lista exata de fontes alterados/adicionados: validation/0.7.0/modified-code-files.json.

## Pendências objetivas

1. Executar no Windows 10/11 x86/WOW64 com dispositivos 125–8000 Hz; testar foco, hotplug, aquisição, menus e múltiplos consumidores.
2. Confirmar que as guardas locais habilitam os dois pontos esperados e medir yaw/pitch efetivo, limites, inversão e mudanças no slider.
3. Reconstruir os três caminhos escalares restantes e rotinas de veículos/sniper/transições antes de declarar normalização geral.
4. Investigar dependências temporais/projeção nesses caminhos com código/desassemblagem ou medições suficientes; implementar apenas causas comprovadas.
5. Repetir a matriz de FPS, proporções/resoluções e mods no jogo; medir overhead/latência com QPC/ETW e hardware apropriado.

A ausência de GTA não impediu a implementação dos buffers, otimizações e patches angulares fundamentados;
ela limita a classificação de estabilidade e a confirmação da abrangência real. A aceitação integral da especificação permanece aberta.
