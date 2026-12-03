# ModernInputFix 0.8.0-dev — revisão final

## Resultado e classificação

Entrega **funcional experimental**, continuada diretamente dos fontes completos 0.7.0 fornecidos. Há novos ASIs Windows x86 Release e Debug, com recurso 0.8.0.0. Foram implementadas normalizações dos três pontos prioritários restantes, corrigido o planejamento do AimWeapon e reduzido overhead concreto de entrada. Não é uma certificação de estabilidade nativa de todas as cinco áreas.

| Área | Implementação efetiva | Validação obtida | Gate pendente |
|---|---|---|---|
| Advanced SensFix X/Y | Cinco modelos próprios e redirecionamentos para células float; Aim/Follow legado com 0,625H, M16 com H, ped/rocket com 0,75H | Cálculo de produção, HDE32, contratos ordenados, transações e fragmentos x87 emulados | Ativação/rotação/compatibilidade no Windows/GTA |
| Frame-independent sensitivity | Cobertura reconstruída ampliada de dois para cinco caminhos diretos; counts conservados por consumidor com FPS variável | Fórmulas sem timestep no mouse, 245 cenários de captura/consumo variável e matriz de 1650 combinações | Agenda real, clipping, transições/zoom/automação no jogo |
| Aspect ratio sensitivity | Cinco caminhos diretos analisados: FOV solicitado e aspect/projeção separados | Reconstrução PC e matemática de projeção; nenhuma causa de compensação angular global demonstrada | Matriz real de resoluções/viewport/mods |
| Buffered Raw Input | Política adaptativa anterior preservada, clock redundante removido no cap, perda potencial de lote consumido inválido registrada mesmo sem estatísticas | Testes anteriores e novos de buffer, erro após prefixo, layouts, crescimento, controle e perda explícita | APIs reais x86/WOW64, dispositivos e foco |
| Input overhead | Retorno rápido sem transições e cache hit sem teste redundante, mantendo múltiplos dispositivos | Duas campanhas de cinco rodadas intercaladas, repetição/alternância 1/8/64 devices e integridade | Custos QPC/SRW e latência física Windows |

Nos cinco caminhos diretos, independência temporal/de aspect é uma propriedade da transformação existente em contexto equivalente. Não se criaram patches ou INIs artificiais para fingir implementação dessas propriedades. O produto não altera globalmente CTimer/FOV.

## Correções de câmera

A pesquisa anterior foi reaproveitada. GTA-Reversed ainda mantém as três rotinas prioritárias como stubs, por isso a reconstrução foi complementada por desassemblagem PC e fonte correspondente do projeto público gtasa-pc-matching, com revisões exatas registradas. Não foi incorporada sua implementação GPL.

- AimWeapon P0 usa −2,5/+4, não −3/+4. Sua leitura H é posterior à V; o planner 0.7 só aceitava H anterior e rejeitava o ponto. A 0.8 corrige a direção da busca e valida o fluxo ordenado do bloco de mouse até a soma em yaw/pitch. O ganho vertical normalizado é 0,625H.
- FollowPedWithMouse usa −2,5/+4, com mouse separado de sticks, controles desabilitados e câmera automática. Aplica também 0,625H no ponto correspondente.
- M16_1stPerson, compartilhada com sniper/câmera, usa −3/+3. Usa referência H nos dois eixos, sem 3/4. A guarda confere os coeficientes, o trecho de FOV/escalas e os gates locais de controles/menu/pausa.
- Ped primeira pessoa e Rocket mantêm −3/+4 e o fator 0,75H. A certificação não depende mais de encontrar constantes 3 e 4 nas proximidades.
- O registro dos pontos, as relações de ganho e os estados por rotina foram consolidados. Antes da escrita transacional, o contrato é revalidado com as demais threads pausadas. Restore exige ownership dos operandos, sem depender de que terceiros mantenham a matemática intacta.

A câmera livre padrão FollowPed_SA normalmente já usa −2,5/+2,5 com H em ambos os eixos; veículos possuem mouse look −2/+2 com H. Esses caminhos não receberam normalização redundante. **Os multiplicadores personalizados cobrem os cinco pontos redirecionados, não todos os modos.** WheelCam/cinematográficas/scripts/modos externos continuam fora de uma promessa genérica de SensFix.

Sensibilidade de referência, slider, inversão do CPad, counts, FOV/zoom, limites, filtros de sticks, recoil/bump, dispersão, hitboxes, mira e cadência não foram substituídos. As fórmulas/endereços/matriz detalhados estão em CAMERA_ENGINE.md.

## Integridade, arquitetura e desempenho

O Core Raw Input continua independente da disponibilidade de patches de câmera. Mantêm-se os consumidores separados, acumuladores coerentes, lifecycle de eventos, proteção de slots, leitura individual da mensagem WM_INPUT removida, decoder limitado e recuperação de erros anteriores. Não se reescreveu a infraestrutura de hooks, nem se introduziu busy waiting, prioridade de tempo real ou afinidade.

A remoção de `used` no cache hit fundamenta-se na invalidação obrigatória em Remove; não é acesso especulativo a um slot reciclado. O novo retorno sem flags preserva held agregado e deixa as transições/wheel no caminho completo. No cap de quatro lotes, a drenagem faz quatro consultas de clock em vez de cinco; o tempo continua verificado nas fronteiras em que outro lote poderia começar. Os alvos 250/1000 us não foram retunados sem evidência nativa.

Um lote malformado retornado pelo sistema já foi consumido e não pode ser recuperado por nova leitura. A 0.8 registra a quantidade potencialmente perdida mesmo com estatísticas desligadas, preserva prefixos válidos anteriores e solicita fallback, sem replay de prefixo.

Na campanha final, mediana das médias de cinco rodadas, ns/relatório:

| Cenário | 0.6 | 0.7 | 0.8 |
|---|---:|---:|---:|
| Capture 8000 | 40,561 | 42,893 | 37,869 |
| Queued 4000 | 46,619 | 47,220 | 44,996 |
| Queued 8000 | 46,878 | 46,729 | 42,533 |

No lookup repetido com um mouse, mediana das medianas: 7,772 / 8,112 / 6,157 ns. Com 64 devices alternados: 20,821 / 21,328 / 17,833 ns. Há dispersão e resultados desfavoráveis: por exemplo, o P99 queued 8000 da 0.8 ficou 65,566 contra 63,210 ns da 0.7; uma rodada de capture 500 chegou a 77,220 ns. O baseline sequencial inicial teve forte ruído e a regressão histórica de lookup não se repetiu nele. Não se atribui o percentual histórico inteiro ao algoritmo nem se seleciona só o melhor resultado.

As duas campanhas, seus CSVs completos, ordem de execução, warm-up, métricas CPU/API e limitações estão em BENCHMARKS.md e validation/0.8.0. São workloads não ritmados do host, não polling físico, ganho de FPS ou input lag total.

## Diagnósticos e compatibilidade

A API de coverage e o writer opcional distinguem ScalarOnly, normalização angular, invariância direta de tempo/projeção, correção escalar externa, conflito, experimental, suspensão e degradação por rotina. Isso evita que a agregação de um único evento esconda quais pontos realmente ficaram ativos.

O trace ganhou sequência no buffer limitado, mas continua sendo observado na entrega DirectInput, não depois da câmera. Não se introduziu um hook adicional exclusivamente para diagnóstico sem uma fronteira suficientemente segura. Não se usa esse trace para anunciar YawGain/PitchGain medidos. NATIVE_VALIDATION.md fornece medição before/after controlada e critérios para excluir amostras automáticas/limitadas/transicionais.

Redirecionamentos H/V conhecidos de SilentPatch são reconhecidos. Contratos alterados ficam scalar-only; detours e operandos desconhecidos recusam o ponto. São guardas locais, não prova de todo fluxo de uma função modificada nem certificação de todos os mods. Não foram executadas combinações reais com SA-MP/open.mp, SilentPatch, WidescreenFix, FusionFix, HighFpsFixes, AspectRatioFixes, CLEO, Mod Loader, ReShade ou overlays.

O Native Fallback restaura apenas patches próprios e mantém sensibilidade suspensa até reinício. Não se adicionou reativação repetitiva: ownership/lifetime e agenda real do handover não foram qualificados no Windows. O bootstrap, a infraestrutura MinHook, o pinning de processo e os mecanismos críticos anteriores foram mantidos.

## Testes efetivamente executados

- Baseline fornecido: 12/12 suítes CTest passaram antes das alterações.
- Fonte final: **14/14 suítes CTest passaram**, zero falhas, incluindo todas as suítes anteriores e a nova execução de fragmentos x87.
- 355 mutações do fluxo aritmético principal rejeitadas por guardas de produção; coeficientes externos, all-H, fronteiras HDE, detours, alvos truncados/ambíguos e transações são exercitados.
- 1650 combinações FOV/FPS/aspect de cinco ganhos e 245 cenários de pipeline com FPS variável, picos, zoom/referência e consumidores independentes.
- 1000 casos de instruções x87 executados em **QEMU i386**, com dados/operandos planejados pelo código de produção e apply/restore transacional no harness. O ELF32 nativo foi recusado pelo ambiente; o log da tentativa está incluído. Não é Windows/GTA e não executa funções de câmera completas.
- ASan+UBSan passaram na suíte nova e nos três programas de integridade. TSan passou nos três programas, incluindo 40.000 relatórios diagonais, quatro consumidores e reutilização controlada.
- LeakSanitizer falhou por ptrace e não foi marcado como aprovado; o rerun desativou apenas leak detection. O teste HDE exclui o sanitizer de alinhamento para seus acessos x86 preexistentes; bounds e demais checks permanecem.
- Nove testes adversariais do verificador PE passaram contra o ASI novo. Os três smokes com headers reais Windows foram cross-compilados, sem execução nativa.

As primeiras falhas de link do logger no harness, a invocação incorreta do teste PE e a indisponibilidade do LSan foram preservadas nos logs. O link do harness foi corrigido para incluir a nova API de coverage; o teste PE foi reexecutado pelo comando próprio. Os logs finais e JSONs registram o resultado válido, sem apagar os erros iniciais.

## Build, pacote e licenças

CMake 4.5.1 + MinGW-w64 GCC 14-posix, Windows i686. Release e Debug compilados do fonte atualizado com -Wall -Wextra -Wpedantic -Werror no código próprio; logs finais sem warnings/erros. Não foi reutilizado o ASI anterior.

Ambos: PE32 DLL, Intel i386, ASLR, DEP/NX, relocations e recursos 0.8.0.0. Imports KERNEL32.dll, msvcrt.dll, USER32.dll; sem dependência adicional de DLL GCC. BUILD_PROVENANCE.json contém SHA-256 dos binários/base, ferramentas e limites da verificação. SHA256SUMS cobre os arquivos distribuídos.

Código original MIT, créditos e licenças preexistentes preservados. Não se incorporaram funções dos projetos GPL/sem licença; referências, commits e hashes dos arquivos pesquisados estão documentados. Não há telemetria externa, detecção de versão/hash do GTA, mecanismo de combate ou evasão de anticheat.

Fontes alterados/adicionados estão listados exatamente em `validation/0.8.0/modified-code-files.json`. Destaques: camera_flow_contract.h, camera_operand_plan.h, camera_sensitivity.h, sensitivity_fix.cpp/.h, camera_probe.h, device_manager.cpp, raw_input.cpp, logger_windows.cpp, versão/CMake, novos testes/runners e CI. O plano e a execução estão em docs/IMPLEMENTATION_0_8_0.md.

## Pendências objetivas

1. Confirmar que os contratos ativam cada ponto esperado no executável carregado e medir resposta angular antes/depois em Windows/GTA/SA-MP/open.mp, especialmente AimWeapon.
2. Validar clipping, sniper/zoom, inversão, menu, interiores, transições, gamepad, veículos e mods externos em sessões reais. Preservar classificação de movimentos automáticos.
3. Executar a matriz Windows 10/11, x86/WOW64, dispositivos 125–8000 Hz, foco/hotplug/overlay, handover nativo e encerramento.
4. Medir overhead/contenda/wakeups com QPC/ETW e hardware; medir mouse-to-photon apenas com instrumentação apropriada.
5. Caso se deseje multiplicadores personalizados universais ou diagnóstico pós-câmera integrado, ampliar os pontos/ownership somente com contratos locais suficientes. Esses comportamentos não são prometidos pela cobertura atual.

A ausência do GTA não impediu os três modelos e seus patches experimentais. Ela limita a certificação nativa e não deve ser escondida por fixtures ou relatórios. Esta entrega amplia funcionalmente a câmera e corrige causas concretas, com os gates restantes explicitados.
