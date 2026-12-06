# Qualificação manual — ModernInputFix Feature Completion

Este protocolo não registra testes executados. GTA SA, SA-MP, open.mp e dispositivos físicos não estão disponíveis no ambiente de desenvolvimento. Um CI aprovado não substitui esta qualificação.

## Preparação e comparação

1. Registre Windows/build, CPU/GPU, monitor, resolução, escala DPI, FPS/limitador, mouse/polling, sensibilidade do jogo, cliente/servidor e lista/ordem dos ASIs. Não envie nomes de dispositivos/identificadores privados desnecessários.
2. Guarde saves, INIs e instalação. Teste primeiro numa cópia limpa. Não instale HighPollingRateFix junto: há sobreposição no processamento do mouse.
3. Compare, sob as mesmas condições, jogo sem o plugin, baseline `371d4e9` e commit final do PR. Use os mesmos ASI Loader, INI, sensibilidade, mapa, posição e movimentos. Reinicie entre configurações; o plugin é process-pinned e não suporta hot unload/reload.
4. Valide SHA-256 do ZIP e seus membros; registre commit/proveniência do pacote. Comece com `ModernInputFix.ini`. Depois copie o perfil de testes sobre esse arquivo, preservando a cópia original.
5. Para investigar, habilite diagnósticos temporariamente. Colete `ModernInputFix.log`, INI efetivo, horário/caso e passos mínimos. Logs são limitados; reinicie para um arquivo novo por cenário. O perfil de testes inclui câmera controlada, não uma declaração de estabilidade.

## Critérios por cenário

| Cenário | Procedimento | Aprovação observável |
|---|---|---|
| Startup/encerramento | Inicie/saia dez vezes; examine logs e crash dumps. | Nenhum crash, hook inválido, clip preso ou processo residual atribuível ao plugin. |
| Raw efetivo | Procure `pipeline.export_hook_installed`, `consumer.first_raw_read`, `raw.first_report_received`, `consumer.first_movement_returned`; registre formato/capacidades/fallback. | Todos os marcadores pertinentes aparecem; setter/Acquire bem-sucedido sozinho não comprova uso Raw. |
| Movimento/sensibilidade | X, Y e diagonais, ambos sinais, movimentos pequenos e grandes; LinkAxes=0 e multiplicadores distintos. | Direção preservada, eixos independentes, sem quantização perceptível, aceleração, inversão ou salto. Compare com sensibilidade nativa preservada. |
| Câmeras suportadas | A pé/FollowPedWithMouse, AimWeapon, primeira pessoa, M16/sniper e rocket; troque armas e zoom. | Resposta consistente no contexto equivalente; FOV/zoom/gates originais preservados, sem transformação duplicada nas transições. |
| Outros caminhos | Câmera padrão/livre, veículos terrestres, motos, aeronaves, espectador SA-MP, scripts e câmeras especiais. | Nenhuma correção inesperada; fallback em caminhos desconhecidos. Não inferir cobertura de cinco sites para todos esses modos. |
| FPS | 20/30/60/75/100/120/144/165/240/360, variável e spikes/pausas. | Mesmo deslocamento físico em contexto equivalente produz distância angular equivalente dentro de tolerância previamente registrada; sem salto ao retomar. |
| Aspect ratio | 4:3, 5:4, 16:10, 16:9, 21:9, 32:9; altere resolução e zoom. | Consistência angular conforme contrato, sem mudar FOV. Distância visual em pixels não é equivalente a ângulo. |
| Foco/menus | Alt+Tab, minimizar, overlay, menu, troca de janela e retorno; segure/solte botões fora do foco. | Nenhum movimento antigo reaparece, botão fica preso ou cursor permanece limitado indevidamente. |
| Hot plug | Conecte/desconecte durante atividade e sem consumidores; dois mouses, movimento absoluto quando disponível. | Sem baseline absoluto antigo, slot inválido, botão residual ou perda do dispositivo saudável. |
| Buffered | Compare BufferedInput=0/1 e LowLatencyMode=0/1; FPS baixo e rajadas. | Sem replay, perda aparente, retenção ou diferença indevida de deslocamento/botões/wheel. |
| Polling físico | 125/250/500/1000/2000/4000/8000 Hz quando suportado; sessão prolongada. | Integridade de movimento/botões e CPU aceitável; registrar hardware/medição. Testes sintéticos não validam o dispositivo físico. |
| Conflitos | Adicione individualmente SilentPatch, WidescreenFix, HighFpsFix, GInput, Mod Loader, CLEO, ReShade/overlays e ASI Loader; depois combinações. | Alterações estrangeiras preservadas; conflito isola somente o caminho afetado, sem sobrescrita ou crash. Registre versões/ordem. |
| Ownership | Compare ordem de carregamento e plugin de câmera concorrente; acompanhe estados/índices nos logs. | Sem restauração de bytes estrangeiros ou salto na desativação; Degraded é limitação explícita, não sucesso. |
| Duração | Sessões de ao menos uma hora com mudanças de modos/foco/dispositivos. | Sem crescimento anormal de memória/CPU, travamento, drift, acúmulo ou estados residuais. |

## Registro e decisão

Registre resultado por combinação e cenário: PASS, FAIL, BLOCKED ou NOT RUN; anexos, commit e evidência. Para ângulos, defina previamente método reproduzível, repetições e tolerância baseada na resolução da medição; não invente tolerância após ver o resultado. Mouse-to-photon requer instrumentação física específica e não pode ser deduzido de QPC interno.

Uma falha precisa de reprodução mínima A/B e logs antes de atribuição ao plugin. Não promova câmera/sensibilidade ao perfil conservador apenas por testes sintéticos ou laboratório Win32. A classificação **PRODUCTION VALIDATED** exige evidência real correspondente, incluindo combinações declaradas compatíveis.
