# Gate 0.10.0-dev

O CI preserva os três smokes anteriores e acrescenta native_camera, em Debug/Release. Reproduza no Developer Prompt MSVC x86: `python tools/run_native_camera_smoke.py --configuration Debug` (ou Release). Compila código de produção e HDE com headers/APIs Windows reais, sem MIF_HOST_TESTING. Sete processos isolados cobrem instalação/update/retirada/handover, referências inalteradas, edição estrangeira, flow/coefficient, overflow seletivo e falha de leitura. Fixtures x86 independentes em memória executável não são execução do GTA. O caso unchanged mede custo de revalidação com QPC e não mouse-to-photon. Fonte/limites e resultados efetivos em docs/REPORT_0_10_0.md; roteiro de jogo em docs/MANUAL_SAMP_0_10_0.md. Procedimentos históricos abaixo continuam referências, não aprovação antecipada da versão corrente.

# Validação nativa — ModernInputFix 0.9.0-dev

**Qualificação dentro de GTA SA, SA-MP e open.mp permanece pendente.** Os resultados dos builds e smokes Windows da versão atual estão em docs/REPORT_0_9_0.md. As compilações x86, os doubles, sanitizers e o QEMU não preenchem esses gates. Este procedimento permite registrar resultados reais sem confundir conservação de counts, ganho angular, projeção e latência.

## Preparação reproduzível

1. Use uma cópia própria do GTA San Andreas 1.0 US e um ASI Loader x86. Registre Windows 10/11, CPU, GPU, driver, mouse, DPI, polling configurado, resolução, modo de janela, limitador de FPS e lista/versão dos mods. Não há identificação automática do executável por hash/versão no plugin.
2. Faça backup do INI e da instalação de teste. Remova o HighPollingRateFix original da mesma sessão: ele é substituído, não complementar. Instale somente `ModernInputFix.asi` Release na pasta de plugins que seu loader carrega; o ASI em `debug/` é uma alternativa de diagnóstico, nunca uma segunda instância.
3. Compare `SHA256SUMS`. Em um Developer Command Prompt x86, compile com `powershell -File tools/build-release.ps1 -Configuration Release` e repita com Debug se quiser validar MSVC. Rode `python tools/verify_pe.py caminho/ModernInputFix.asi` e `python tests/tooling/test_verify_pe.py caminho/ModernInputFix.asi`.
4. Antes do jogo, execute `python tools/run_native_startup_smoke.py`, `python tools/run_native_input_smoke.py` e `python tools/run_native_directinput_smoke.py` em Windows/MSVC x86. Esses testes não instalam câmera no GTA e não substituem as etapas seguintes. Preserve stdout/stderr, exit code e ferramenta utilizada.
5. Comece com o perfil normal: Raw Input ativo, BufferedInput=0, Sensitivity.Enabled=0. Confirme menus, movimento, botões, scroll e aquisição. Depois copie `ModernInputFix.testing.ini` para `ModernInputFix.ini` e reinicie. O arquivo testing não é selecionado automaticamente.
6. No testing, confirme eventos de export hook, CreateDeviceA, proxy, raw.ready, primeiro relatório e primeiro movimento. Leia as cinco linhas `camera_coverage`: angular só conta como ativo quando o flag correspondente está presente. Row 4 é AimWeapon; ScalarOnly/Conflict/Degraded não são normalização angular ativa. `Native` nos flags significa fórmula naturalmente invariante reconhecida, não um teste nativo aprovado.

Registre cada linha de teste como PASS/FAIL/NOT RUN com configuração e evidência. Não considere ausência de crash por poucos minutos como certificação completa.

## Matriz de entrada, câmera e modos

Execute primeiro sem mods adicionais, depois em GTA solo, SA-MP 0.3.7, SA-MP 0.3.DL e open.mp separadamente. Use local de teste permitido e controle manual do mouse; não crie macros, disparos automáticos ou movimentos sintéticos.

| Cenário | Ação | Critério |
|---|---|---|
| Câmera livre a pé | Movimentos pequenos, grandes, diagonais e ambos os sentidos | Counts preservados; câmera livre padrão pode usar FollowPed_SA já equilibrada, sem patch adicional |
| Mira comum SA-MP | Pistola, shotgun, SMG, AK47, M4 e country rifle; mirar/parar repetidamente | Row 4 ativa quando contrato permite; ganho 2,5:2,5 com FixAxisImbalance e LinkAxes; zoom original mantido |
| FollowPedWithMouse legado | Se seu contexto realmente o seleciona, confirme a entrada 0x50F970 no debugger | Row 1; ganho 2,5:2,5; não presumir que toda câmera livre o usa |
| Sniper | Teste todos os níveis de zoom, wheel/teclas, entrada/saída de mira | M16 row 2; coeficientes 3:3, redução intencional com FOV preservada |
| Primeira pessoa/runabout | Confirme a rotina realmente chamada; movimentos e limites | Row 0 quando 0x50EB70 é usado; 3:3 após normalização |
| Rocket/heat seeking | Movimento livre, aquisição/saída da câmera | Row 3; 3:3 no mouse, lógica de arma original |
| Veículos e motos | Mouse look, steering/flying ligado/desligado, entrar/sair, passageiros | Câmera direta já usa H em ambos os eixos; sem patch angular adicional; limites e retorno automáticos originais |
| Câmeras automáticas | Fades, interior, cutscene, trem, menu, morte e respawn | Sem normalização indiscriminada da rotação automática |
| Gamepad | Mouse parado; sticks e alternância mouse/stick | Ganho/filtros de sticks não alterados pelos operandos do mouse |

Teste sensibilidade baixa/média/alta, X/Y=1/1, 0,5/2 e 2/0,5, LinkAxes ligado/desligado, FixAxisImbalance desligado, PreserveGameSensitivity ligado/desligado e inversão vertical/horizontal no menu. Reinicie depois de editar INI. Ao mover o slider com Preserve ligado, as referências devem atualizar sem multiplicação cumulativa; desligado, devem ficar nas referências iniciais. Multiplicadores personalizados cobrem os cinco pontos redirecionados, não todos os modos de câmera.

## Medir ganho angular sem atribuição incorreta

O trace do plugin é tomado em `phase=directinput_delivery`, antes da atualização de câmera. **Diferenças entre duas linhas desse trace não provam ganho causado pelos counts.** A sequência ajuda identificar entregas, mas não é um ID de atualização de CCam.

Para uma medição controlada, use debugger/instrumentação local em uma instalação de teste, depois que os patches estiverem ativos. Breakpoints instalados antes do planejamento podem causar rejeição pela guarda local; isso não deve ser contornado no plugin. Não use uma sessão com breakpoints para medir latência/performance.

1. Identifique qual consumidor pertence ao jogo pelo call stack de GetDeviceState/CPad::UpdateMouse; não assuma que slot 0 sempre é o GTA. Registre frame, consumidor, sequência de entrega e Mx/My em CPad.
2. Observe entrada/saída da rotina correspondente. H/V são 0xB6EC1C/0xB6EC18; CCam está em `TheCamera(0xB6F028)+0x174+index*0x238`, com index byte em +0x59. Campos: mode uint16 em +0x0C, pitch em +0xAC, FOV em +0xB4, yaw em +0xBC. Confirme a identidade antes/depois.
3. Registre yaw/pitch antes/depois, FOV solicitado, referência efetiva/células redirecionadas, aspect 0xC3EFA4, timestep 0xB7CB5C e frame counter 0xB7CB4C. Use deltas de yaw desembrulhados em ±pi.
4. Classifique separadamente amostras com limites de pitch, wrap não resolvido, FOV/slider/modo mudando, lock-on, veículo/entidade girando, colisão, câmera automática, menu/fade, pausa, input desabilitado ou múltiplas atualizações não correlacionadas. Não divida por zero nem atribua todo delta ao mouse.
5. Em amostras válidas, compute YawGain=DeltaYaw/Mx e PitchGain=DeltaPitch/My. Compare magnitudes com Cx*q*TargetX e Cy*q*TargetY. Use movimentos isolados por eixo e depois diagonais; limite o stroke para não tocar clipping.
6. Compare correção desligada/ligada no mesmo contexto. Preserve o sinal da inversão e a resposta do FOV. Não interprete pixels percorridos como ângulo sem controlar projeção.

Os contadores agregados de magnitude absoluta podem cancelar de forma diferente entre relatórios e frames. `sum(abs(relatório))` não é igual a `abs(sum(frame))` em movimentos alternados; essa diferença não demonstra perda. Use strokes unidirecionais ou registro assinado adequadamente correlacionado para auditoria de counts.

## FPS, frametime e conservação

Teste 25, 30, 60, 75, 90, 120, 144, 165, 240, 360 e 500 FPS, além de 30→144, 144→30, 60→240, 240→60, oscilações aleatórias e picos de frametime. Use mesmo mouse/DPI, FOV e referência para comparar ângulo/count; uma mudança intencional de FOV invalida comparação de ganho constante.

Em cada condição, faça strokes manuais equivalentes e movimentos pequenos. Registre relatórios recebidos, counts assinados entregues por consumidor, frames sem novo relatório, ganho angular e erro acumulado antes dos limites. Leituras sem novos counts devem retornar zero; consumidor secundário não deve drenar os movimentos do jogo. Amostras de pausa/fade/desabilitação são classificadas à parte, pois o próprio jogo pode descartar input legitimamente.

Não altere globalmente CTimer para a medição e não declare que um filtro de câmera automática é falha de conservação de Raw Input.

## Resolução, aspect e FOV

Teste todos os seguintes modos: fullscreen, windowed e borderless. Troque resolução durante a sessão e reinicie quando necessário para distinguir recuperação do jogo e do plugin.

- Aspectos: 4:3, 5:4, 16:9, 16:10, 21:9 e 32:9.
- Resoluções: 800×600, 1024×768, 1280×1024, 1280×720, 1920×1080, 1920×1200, 2560×1440, 2560×1080, 3440×1440, 3840×2160 e 5120×1440.

Compare ângulo/count com FOV solicitado equivalente. Registre separadamente o FOV convertido de renderização e o viewport. Widescreen/FOV pode alterar pixels/count sem alterar ganho angular. Confira mira/zoom/transições com e sem correções widescreen; não aplique aspect/(4/3) manualmente à sensibilidade para obter um resultado esperado.

## Buffered Raw Input e dispositivos

Repita BufferedInput=0 e 1, LowLatencyMode=0 e 1, com polling físico 125/250/500/1000/2000/4000/8000 Hz quando o hardware suportar. Verifique a frequência realmente configurada; workloads de 8000 relatórios do host não são substitutos.

- Movimentos negativos/diagonais, pequenos counts, wheel nos dois eixos, cliques curtos, botões mantidos e vários botões.
- Um mouse, dois mouses alternados, remoção do mouse ativo com botão pressionado, chegada de outro dispositivo e reutilização do slot.
- Alt+Tab repetido, janelas auxiliares, menu, mudança de monitor/DPI, minimizar e restaurar, sessão de longa duração e encerramento do processo.
- Overlay abrir/fechar, foco de outra janela do mesmo processo, perda de aquisição DirectInput e recuperação de foco sem cursor preso ou botões grudados.
- Rajadas/backlog: progresso de controles/hotplug durante entrada contínua. Buffer deve permanecer alinhado, reutilizado e limitado; nenhuma alocação por relatório.
- Em x86 nativo/WOW64, conferir layouts, botões e devices; quando possível observar GetRawInputBuffer para confirmar o contrato efetivo do Windows.

A mensagem WM_INPUT já retirada por GetMessage é lida individualmente antes do default processing; o buffer trata mensagens restantes. Falhas de API devem manter prefixos já publicados. Lote consumido e malformado pode representar perda irrecuperável: o diagnóstico deve contá-lo, sem replay nem promessa de recuperação pelo fallback.

## Compatibilidade, ownership e fallback

Monte uma matriz incremental: instalação limpa; SilentPatch; WidescreenFix/FusionFix; AspectRatioFixes; HighFpsFixes; depois combinações usadas pelo jogador. Registre versões e ordem de carregamento. Acrescente separadamente Crashes.asi, Mod Loader, CLEO, ReShade e overlays. A combinação completa não foi certificada por esta entrega.

Confirme que SilentPatch H/V é reconhecido sem aplicar o fator duas vezes. Contratos matemáticos alterados devem ficar ScalarOnly; detours/operandos desconhecidos devem recusar só a rotina afetada. Uma falha de câmera não pode desativar o Core Raw Input.

Para Native Fallback, provoque uma perda de aquisição ou conflito de registro controlado em teste e observe eventos/HRESULTs, a entrega nativa e o cursor. Não edite memória arbitrária em servidor público. Depois do handover, operandos ainda próprios devem retornar ao valor anterior; alterações externas posteriores não devem ser sobrescritas. A sensibilidade permanece suspensa até reiniciar. Não se espera reinstalação automática. Faça fault injection de proteção/escrita apenas em harness/processo de laboratório, não durante jogo normal.

Confirme ausência de crash/deadlock ao sair. O módulo usa lifetime de processo/pinning; não se promete hot-unload seguro. Não tente retirar a DLL enquanto o jogo mantém proxies/trampolines.

## Performance Windows e resultados

Use QPC para intervalos internos e ETW/WPR/WPA para wakeups, switches, CPU e contenção. Documente warm-up, duração, ordem alternada, carga do host e várias repetições. Compare diagnóstico desligado e ligado separadamente; não grave por relatório. Os alvos de 250/1000 us são objetivos de drenagem entre lotes, não deadline nem input lag total.

Relate por cenário média, mediana, P95/P99, dispersão, CPU, relatórios/lotes, chamadas de API e integridade. Mouse-to-photon exige medição apropriada de hardware; sensor e hardware latency não são inferidos de QPC. Registre também pioras e falhas.

Modelo de registro: data; Windows; cliente/mods; mouse/DPI/polling; modo de câmera/rotina; INI; FPS/frametime; resolução/viewport; FOV base/render; counts por consumidor; yaw/pitch antes/depois; flags/limites/transição; resultado; caminho dos logs. Não marque um teste NOT RUN como aprovado.
