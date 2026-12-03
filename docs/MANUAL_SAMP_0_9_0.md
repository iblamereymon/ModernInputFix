# Validação manual SA-MP — 0.9.0-dev

## Preparação

Use uma instalação de GTA SA 1.0 US de sua propriedade, Windows 10/11 e ASI Loader x86. Faça backup do INI e dos arquivos. Use servidor privado/local de teste permitido. Registre data, cliente SA-MP 0.3.7/0.3.DL ou open.mp, executável, mods e versões, Windows, CPU/GPU, mouse, DPI/polling, resolução/aspect, FPS/limitador e checksum do pacote.

Baixe ModernInputFix-0.9.0-dev-Release-x86.zip dos artefatos do PR. Confira o .sha256 externo com Get-FileHash, extraia e confira SHA256SUMS. Instale uma única cópia do ASI onde o loader carrega plugins. Remova o HighPollingRateFix concorrente da sessão de teste. Use Debug como alternativa de diagnóstico, nunca como segunda instância. O módulo é fixado durante o processo; encerre o jogo para trocar o ASI.

Comece pelo ModernInputFix.ini normal. BufferedInput=0 e Sensitivity.Enabled=0 estabelecem a referência. Confirme funcionamento de teclado, mouse, menus, botões e scroll. Registre falhas e logs. Em seguida copie ModernInputFix.testing.ini sobre ModernInputFix.ini e reinicie. O perfil testing habilita câmera, buffered e diagnóstico. Preserve uma cópia do perfil usado em cada linha da matriz.

## Sequência de testes

| Grupo | Execução controlada | Evidência e critério |
|---|---|---|
| Baseline e aquisição | Entrar/sair do jogo, abrir menu, clicar UI, alternar aquisição | Entrada utilizável, sem replay de movimento antigo; eventos de raw.ready/proxy/movimento quando habilitados. |
| Sensibilidade | X/Y=1/1, 0.5/2, 2/0.5; LinkAxes=0 e depois 1; slider do jogo baixo/médio/alto | Movimentos horizontais, verticais, diagonais, pequenos/grandes e nos dois sentidos; sem inversão ou aceleração artificial. Preserve o slider quando PreserveGameSensitivity=1. |
| Mira e câmera | A pé, mira comum, sniper em níveis de zoom, rocket, primeira pessoa e retorno ao modo anterior | Verificar camera_coverage por rotina; ScalarOnly/Conflict/Degraded não certificam normalização angular. Observe saltos, clipping e transições. |
| Veículos e espectador | Entrar/sair de carro/moto, passageiro, mouse look, espectador do cliente e retorno ao personagem | Registrar modo/rotina efetivos quando possível. Cobertura nova não foi adicionada; movimentos automáticos e caminhos desconhecidos mantêm comportamento original. |
| Estados | Menus, mapa, chat, morte/respawn, interiores, perda de controle, troca de arma, foco/Alt-Tab e retorno | Sem backlog artificial, botões presos ou retomada de uma época antiga. Reaquisição precisa começar limpa. |
| Buffered/polling | Perfis buffered=0/1, polling físico suportado entre 125 e 8000 Hz | Rajadas, movimento contínuo, botões/wheel e desacoplamento produtor/consumidor. Configuração de polling deve ser confirmada pelo dispositivo. |
| Hot plug | Mouse A/B, desconexão durante movimento/botão pressionado, reconexão e troca entre dispositivos | Coerência X/Y, estado de botões das fontes restantes e ausência de movimento espúrio. |
| Fallback | Conflito de registro/aquisição controlado em laboratório | Entrega nativa ou erro previsto, restauração somente de patches próprios, câmera suspensa até reinício. Fault injection arbitrária em servidor público fica fora deste procedimento. |

Para FPS, compare 30, 60, 75, 100, 120, 144, 165, 240 e 360 quando suportados, FPS variável, spikes e pausas. Para projeção compare 4:3, 5:4, 16:10, 16:9, 21:9 e 32:9, incluindo troca de resolução durante a sessão. Separe ganho angular de deslocamento visual na tela e registre FOV/zoom. Use deslocamentos físicos equivalentes e câmera/contexto equivalentes. Movimentos automáticos e transições precisam ser classificados antes de atribuir diferenças ao mouse.

O trace do plugin é directinput_delivery, anterior à atualização da câmera. A diferença entre duas amostras não prova ganho pós-câmera. Para resposta angular real use a correlação before/after descrita em ../NATIVE_VALIDATION.md, com instrumentação apropriada e amostras excluindo limites/automação/transições. Defina tolerância pela repetibilidade do dispositivo/instrumento e registre seu método.

## Compatibilidade e desempenho

Execute primeiro sem mods adicionais e depois combinações identificadas de SilentPatch, WidescreenFix/FusionFix, Ultimate ASI Loader, HighFpsFix, GInput, ReShade, overlays e Mod Loader. A combinação ModernAim de FusionFix sintetiza entrada e requer teste específico de composição com SensFix, conforme CAMERA_PATHS_0_9_0.md. Registre cada cliente e cada combinação separadamente.

Para CPU/frametime/contenda use QPC/ETW/PresentMon apropriados, documentando versões e método. Mouse-to-photon exige instrumentação física. Os percentis dos benchmarks de host não constituem essa medição.

## Registro e aceitação

Cada resultado deve conter versão/commit/hash, perfil, cenário, esperado, observado, PASS/FAIL/NOT RUN, log e evidência visual/instrumentada. Em crash, preserve dump, log e reprodução mínima. Se houver regressão, suspenda a promoção do recurso e volte à configuração de referência. Um intervalo curto sem crash fornece apenas evidência daquele cenário. A Camera Engine continua experimental até uma matriz real suficiente ser concluída.
