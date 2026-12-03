# ModernInputFix 0.4.0-dev — relatório técnico final

## Entrega e controle de execução

Fonte derivado diretamente da 0.3.1-dev, commit b772db6eb0c5862d804ee56da43dda2de97fcf98.
As quatro fases foram executadas uma vez. Houve uma única rodada final completa (9/9 grupos)
e uma tentativa de compilação Release x86, aprovada. Não foram criados checkpoints ou ZIPs
intermediários nesta execução. A etapa de implementação encerrou após esses resultados;
apenas documentação, integridade e empacotamento continuaram. Orçamento: 45 minutos;
a verificação final de código/build terminou em 20.32 minutos.

Esta é uma build de desenvolvimento. GTA/SA-MP e Windows nativo não foram executados aqui.
O travamento relatado e o log 0.3.1 são evidências distintas e podem ser de computadores
diferentes. Os defeitos reproduzidos abaixo não provam, sozinhos, a causa daquela ocorrência.

## Fase 1 — Hotfix crítico

| Problema confirmado no fonte/teste | Causa | Correção / limite |
| --- | --- | --- |
| Chegada duplicada solta botão direito e reinicia referência absoluta | RawInputWndProc chamava RemovePhysicalDevice antes de distinguir ARRIVAL de REMOVAL | PhysicalDevices::Arrive reconhece dispositivos conhecidos sem limpar estados; somente REMOVAL remove. Movimentos/latch/botões de outros dispositivos preservados |
| Registro renovado a cada segundo com overlays ativos | EnsureRegistration ignorava igualdade de target/flags quando OverlaySupport=1 | Registro idempotente; chamadas somente em alterações reais ou uma notificação a observador ReShade positivamente identificado |
| Disputa pelo registro de outro componente | Manutenção reclamava o registro de volta | Preserva dono estrangeiro; exceção NVIDIA mantida; dono desconhecido solicita fallback nativo uma vez, sem disputa permanente |
| Fallback deixa registro próprio ativo enquanto tenta adquirir o original | EnterPassthrough liberava slot mas não o registro de processo nem NOLEGACY | YieldRegistrationIfIdle libera apenas registro ainda próprio e somente sem consumidores Raw adquiridos; ocorre antes do Acquire nativo. Consumidor secundário não desregistra o principal |
| Aquisição Raw podia anunciar sucesso após erro ao habilitar captura | Registro podia falhar durante transição | Revalida CaptureStopped e usa HRESULT real do dispositivo original ou INPUTLOST, conforme SafeFallback |

Resultados direcionados: seis dos sete casos críticos iniciais falharam na 0.3.1; a proteção
do consumidor secundário já passava. Após uma correção, sete passaram. Dois testes adicionais
confirmam uma única ressincronização do observador e ausência de disputa com o dono NVIDIA.
Entradas X/Y, botão direito, latch, base absoluta, aquisição nativa e falhas propagadas foram
exercitados no código de produção, com fronteiras Win32/COM simuladas.

O registro possui um SRW de controle, separado dos acumuladores. A habilitação do consumidor
e a liberação por inatividade são coordenadas; janela de registro publicada atomicamente e
invalidada na limpeza. g_legacySuppressed passou a atômico porque a transição nativa também
pode liberá-lo na thread consumidora. Não foram adicionadas esperas ativas, afinidade, prioridade
real-time ou mudanças globais do timer.

O log fornecido foi confirmado como 0.3.1-dev, com fallback e notificações repetidas. A origem
física dessas notificações não foi inferida como certeza: elas também podem ocorrer por hardware
ou por registro renovado. A correção remove as duas operações destrutivas confirmadas, sem
desligar HotPlugSupport ou OverlaySupport.

## Fase 2 — Sensibilidade, DPI e cursor

UpdateSensitivity agora é chamado somente após validação de captura, foco, ponteiro, formato
e aquisição no GetDeviceState Raw imediato. GetDeviceData e leituras nativas não ativam patches.
Quatro casos negativos reproduziram a atualização precoce; o caso válido era o controle positivo.
Os cinco passam após uma correção.

O SensFix conserva a matemática existente: X=H*SensitivityX;
Y=B*(LinkAxes?SensitivityX:SensitivityY), com B=H quando FixAxisImbalance está ativo ou uma
correção uniforme existente já foi reconhecida; caso contrário B=V. LinkAxes=1 ignora o
multiplicador Y. PreserveGameSensitivity=1 segue os valores originais do menu em leituras
válidas; 0 congela os valores iniciais das células manuais. Não há escrita nos escalares
compartilhados do jogo ou multiplicação dos movimentos do cursor. Inversão permanece na câmera.

A transação de patches foi isolada em um header de capacidade fixa, sem nova dependência.
Aplicação valida todos os pontos antes de escrever; escritas conferem comprimento, falhas de
escrita/cache tentam rollback, proteções são restauradas em ordem reversa. Restauração ignora
pontos estrangeiros e recupera os demais ainda próprios. Limpeza incompleta gera Degraded=7,
mantendo células válidas durante a vida do processo. Sete casos de falhas/ownership passaram
na fronteira de memória simulada. Não é prova de transação aplicada dentro do GTA.

DPI Auto preserva o contexto do processo: bootstrap assíncrono não fornece uma barreira segura
antes da criação de UI. As operações de cursor usam o contexto da janela e restauram a thread.
Uma fronteira explicitamente serializada, que o caminho normal ASI não fornece, permite tentar
PMv2, PMv1, SHCore e System; somente indisponibilidade/erro não suportado permite continuar.
Access denied, erro desconhecido ou UI já observada encerram a tentativa. Sete cenários do
InitializeDpi real com APIs simuladas passaram. Não há escala aplicada a deltas Raw ou DPI físico.

DpiScope retinha uma referência à tabela DpiApi fornecida pelo chamador; uma tabela temporária
causou stack-use-after-scope confirmado pelo ASan. Agora guarda apenas o ponteiro da função de
restauração. O teste ASan/UBSan direcionado passou após a correção. Os caminhos normais usavam
tabela estática; não se afirma que esse crash tenha ocorrido no jogo. CursorPosition/Clip mantêm
os contratos existentes, sem refatoração ampla. DPI misto, TextDraws e overlays exigem Windows.

## Fase 3 — Buffered, desempenho e diagnóstico

O algoritmo GetRawInputBuffer existente foi preservado: mensagem já retirada é lida por
GetRawInputData; apenas registros ainda enfileirados pertencem ao lote. Buffer alinhado a oito,
limite fixo de 4 KiB, layouts x86/WOW64 e validação completa antes de emitir registros. Erro da
API desativa batching e registra raw.mode=0; lote já consumido inválido não é reexecutado.
Os testes existentes de fila/decoder/botões/scroll e as regressões passaram. Não há qualificação
real de WOW64 ou contrato de falhas da fila Windows neste ambiente.

O benchmark sintético disponível compara o decoder individual e lotes de 64 nas frequências
modeladas 125/500/1000/2000/4000/8000 e rajada de 16000. validation/decoder.csv contém tempos,
chamadas ao decoder e somas X/Y; todos os volumes conservaram contagem e deslocamentos.
Essas são chamadas ao decoder, não à API Windows. Não se mediram CPU do GTA, latência física,
wakeups ou ganhos de FPS. A economia confirmada de chamadas reais simuladas é a ausência de
20 renovações redundantes nas 20 verificações de manutenção; ressincronização de observador
ocorre uma vez. O bitmap de consumidores inativos e SRW dos acumuladores foram preservados.

OverlaySupport continua ativo. A exceção NVIDIA usa classe/módulo já reconhecidos no projeto.
Um observador tardio com os exports ReShadeRegisterAddon e ReShadeUnregisterAddon em d3d9/dxgi
recebe uma ressincronização, sem chamadas às funções de add-on. ReShade sem esses exports,
proxy com outro nome e ordem de carregamento distinta precisam de teste manual. Não se declara
compatibilidade universal por presença de arquivo.

Os diagnósticos adicionam instalação do export/hook A/W, interceptação DI8, criação/destruição,
aquisição/falha, primeira leitura/movimento retornado, motivo/resultado do fallback e estados
de botões opcionais. Consumidores têm IDs internos. Código de motivo é (ID & 0xFFFFFF)<<8 | razão:
0=outro contrato, 1=interface nativa, 2=buffer nativo, 3=eixo absoluto, 4=formato nativo,
5=cooperação em background. Falhas usam HRESULT do original, sem sucesso artificial.

consumer.active_count conta consumidores adquiridos; raw.device_* refere-se a fontes físicas.
Remoção física informa slot interno; chegada/duplicatas são agregadas. Notificações duplicadas
ficam no diagnóstico verboso, sem limpar entrada. Contadores registram fundo descartado, leituras,
API calls e taxa estimada; essa taxa não mede frequência USB garantida. Agregação mantém count
mais last_code: eventos simultâneos podem compartilhar uma linha; não é um trace completo por ID.
Movimento retornado ao consumidor não prova identidade do chamador ou rotação da câmera.
Escrita permanece na thread do logger; nenhum pacote é gravado individualmente. Limite de 1 MiB
permanece; o final do log pode não ser persistido no encerramento. Sem telemetria externa.

A investigação limitada reutilizou o estudo técnico do projeto em docs/CAMERA_RESEARCH.md:
alguns caminhos têm coeficientes distintos por eixo e FOV/80; igualar H/V não prova igualdade
angular. Deltas são deslocamentos acumulados. Não se acrescentou fator de timestep, resolução
ou 0.75 universal, nem patches de FPS/aspecto sem evidência. Essas correções seguem pendentes.

## Fase 4 — Resultados e build

| Verificação | Resultado real nesta execução |
| --- | --- |
| Rodada completa final | 9/9 grupos CTest, uma rodada, sem repetição |
| P1 | 19 invocações |
| Funcionalidades | 55 invocações, incluindo sete DPI e sete falhas de patch dentro de um programa |
| Hotfix direcionado | 14 cenários |
| Raw | 29 casos existentes; conservação sintética e overflow preservados |
| Integridade | Três programas; 40.000 relatórios diagonais/quatro consumidores e propriedade de notificações |
| Mutações existentes | Dez regressões deliberadas rejeitadas |
| ASan/UBSan | Teste direcionado de lifetime DPI: vermelho antes e verde depois; não foi repetida toda a suíte sob sanitizadores |
| Build | CMake/C++17/MinGW-w64 i686, Release limpo, tentativa 1 aprovada |
| Warnings/erros | Zero nos logs finais de compilação; warnings tratados como erros |
| PE | PE32 DLL i386/0x014c, ASLR, DEP/NX, recursos 0.4.0.0 e relocações |
| Importações | KERNEL32.dll, USER32.dll, msvcrt.dll; suporte de compilador estático |
| Validador PE | Nove testes estruturais aprovados |
| Windows/GTA/SA-MP/hardware | Não executados |

ASI novo: 1133576 bytes.
SHA-256: c56aa07ab1e8789d6061ff699d7feae58d22bbf7e3b73111f72f8ad9ff5a86eb

Logs e resultados reais estão em validation/. Não há reutilização do ASI 0.3.1 ou da tentativa
anterior perdida. Não foram executados Debug, MSVC, Cppcheck, novos testes de mutação, soak
nativo ou uma nova auditoria após o build. A licença MIT, vendor e solução original passaram
na verificação protegida já incluída na rodada final.

## Instalação, configuração e pendências

Remova o HighPollingRateFix original antes de instalar o ASI e o INI ao lado do executável,
com um ASI Loader adequado. Não instale simultaneamente os dois plugins. Reinicie após editar.
ModernInputFix.testing.ini deve ser copiado como ModernInputFix.ini para habilitar Debug e
LogInputStatistics; experimentos continuam desligados. Schema 2 foi mantido, sem novas chaves
fictícias, preservando configurações anteriores. SensFix e Buffered ficam desativados por padrão.

Pendências: confirmação do hotfix na máquina que reproduz o mouse travado; comportamento
Windows de aquisição/registro/overlays; convivência Raw/nativa com múltiplos consumidores;
ordem dos loaders e DirectInput já criado antes do hook; coordenadas/DPI misto e UI SA-MP;
restauração real dos patches e câmeras/armas/zoom/inversão; hardware absoluto/wireless/RDP;
latência, CPU e sessões prolongadas. Dono estrangeiro desconhecido desativa o caminho Raw
por fallback permanente, podendo perder a otimização até reiniciar. Overlays na mesma janela
podem ocultar transições de foco. Pausa de threads não coordena plugins não cooperativos ou
threads criadas depois do snapshot. Limpeza degradada pode manter células antigas; não há hot
unload seguro. Não se certifica ausência global de deadlocks/leaks ou segurança de anticheat.

### Teste manual curto no SA-MP

1. A: sem os dois fixes; B: somente HighPollingRateFix 1.0.7; C: ModernInputFix com SensFix e
   Buffered desligados. Mesmo mouse/DPI/polling, cena, câmera, FPS e restante dos mods.
2. Em C, confirme versão 0.4.0 no log. Entre na gameplay, mova X/Y/diagonal e pressione/solte o
   botão direito. Procure consumer.first_raw_read e consumer.first_movement_returned; confira
   motivo/HRESULT de eventual fallback e se notificações duplicadas mantêm os estados.
3. Alt+Tab, minimize/restaure, abra/feche overlays, remova/reconecte mouse e use dois mouses.
   Teste menus, diálogos e TextDraws, escalas 100–200%, origens negativas e modos de exibição.
4. D: SensFix ligado sozinho; E: Buffered ligado sozinho; F: combinação somente após D/E
   aprovados. Compare câmera livre, mira, sniper, veículos, slider e inversão. Não conclua
   igualdade angular por pixels; mantenha FOV/zoom e evite limites de pitch.
5. Faça passagens 30/60/90/120/144/165/240/360/500 FPS sustentados e proporções disponíveis,
   sem trocar várias variáveis simultaneamente. Medições angulares e benchmarks nativos
   requerem método independente; campos não medidos permanecem não medidos.
6. Guarde o log antes do próximo início, INI, hash do ASI, cliente/loader/mods com versões,
   passos e vídeo do problema. Não envie credenciais. Desligue estatísticas ao medir desempenho.

## Arquivos modificados/adicionados

- .github/workflows/ci.yml
- CMakeLists.txt
- ModernInputFix.ini
- ModernInputFix.testing.ini
- src/HighPollingRateFix.cpp
- src/device_manager.cpp
- src/device_manager.h
- src/dpi_awareness.cpp
- src/dpi_awareness.h
- src/logger.cpp
- src/logger.h
- src/logger_windows.cpp
- src/mouse_device.cpp
- src/mouse_device.h
- src/patch_transaction.h
- src/raw_input.cpp
- src/raw_input.h
- src/sensitivity_fix.cpp
- src/sensitivity_fix.h
- src/version.h
- tests/support/windows.h
- tests/unit/critical_hotfix_tests.cpp
- tests/unit/dpi_initialization_tests.cpp
- tests/unit/dpi_scope_tests.cpp
- tests/unit/patch_transaction_tests.cpp
- tools/run_critical_tests.py
- tools/run_feature_tests.py
