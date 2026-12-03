# Caminhos reais de câmera — pesquisa 0.9.0-dev

A decisão desta pesquisa é manter os cinco pontos comprovados e ampliar a precisão dos testes e da documentação. A câmera padrão a pé e o mouse look de veículos já usam H em ambos os eixos no ramo direto; a evidência consultada não demonstra um desequilíbrio que justifique aplicar 3/4 ou 5/8 nesses caminhos. Espectador multiplayer não tem correspondência única comprovada com uma rotina do jogo. Nenhum novo endereço, hook ou escrita global foi proposto ou implementado nesta tarefa.

Este mapa compara a implementação atual (`src/camera_flow_contract.h`, `src/camera_sensitivity.h`), `CAMERA_ENGINE.md`, o manifesto 0.8 e fontes públicas fixadas em commits. O registro completo de URL, SHA, licença, arquivos e hashes está em [REFERENCES_0_9_0.md](REFERENCES_0_9_0.md). “Confirmado em fonte” não significa executado no jogo ou certificado para qualquer executável/mod.

## Counts, ângulos e imagem

O caminho DirectInput PC em [PC-PAD] lê `DIMOUSESTATE2`, converte X/Y para o estado de mouse float e aplica inversão fora do menu; wheel e botões têm semântica própria. O [GR-PAD] oferece comparação, mas também contém uma adaptação SDL3 que deve ser distinguida da versão original PC. A fonte original não transforma counts em velocidade por segundo nessa etapa.

O pipeline relevante é captura Raw Input → consumidor DirectInput compatível → estado de mouse do jogo → ramo específico da rotina de câmera → limites/movimentos automáticos → transição/projeção. ModernInputFix conserva counts inteiros e altera apenas operandos escalares dos cinco ramos reconhecidos. Por isso a disponibilidade do proxy em um modo não implica cobertura dos multiplicadores de sensibilidade nesse modo. Menus e clientes multiplayer podem consumir entrada por outros caminhos.

Nas fórmulas abaixo, `Mx/My` são os counts após a inversão do jogo, `H/V` são as referências originais e `q=CCam.FOV/80`. São contribuições diretas antes de limites e movimento automático. O FOV da rotina não é necessariamente o FOV convertido que chega ao renderer. Para H/F/contexto constantes, a soma linear dos counts independe de como foi repartida em frames, salvo arredondamento. A afirmação não se estende a clamps, fade-in, lock-on, pausa, mudanças de FOV, colisão ou interpolação. Comparar somente pixels sem identificar projeção não mede ganho angular.

## Dispatch e cobertura

| Contexto real | Rotina e evidência | Contribuição direta mouse: yaw; pitch | Cobertura atual e decisão |
|---|---|---|---|
| Terceira pessoa padrão a pé, `FOLLOWPED` | [PC-CAM] dispatch escolhe `Process_FollowPed_SA` com `USE_FOLLOWPED_SA_WITH_MOUSE=true`; o legado é alternativa explícita | `−2,5 Mx q H; +2,5 My q H`, quando mouse3rd e controles permitem | Sem redirecionamento. Equilibrado no ramo direto; multiplicadores personalizados dos cinco pontos não se aplicam aqui. Não confundir com o nome `FollowPed` do enum interno do plugin. |
| Follow legado com mouse | `Process_FollowPedWithMouse`, contrato atual e evidência PC herdada | `−2,5 Mx q H; +4 My q V` | Ponto existente; razão vertical 0,625 quando contrato angular válido. |
| Aim a pé, de carro e anexado | `AIMWEAPON`, `AIMWEAPON_FROMCAR`, `AIMWEAPON_ATTACHED` → `Process_AimWeapon` em [PC-CAM] | No ramo sem lock-on, mouse3rd e controles permitidos: `−2,5 Mx q H; +4 My q V` | Ponto existente; razão 0,625. O dispatch comum não elimina gates, tabelas por contexto nem limites diferentes. |
| Sniper, M16, helicannon e câmera fotográfica | `SNIPER`, `M16_1STPERSON`, `HELICANNON_1STPERSON`, `CAMERA` → `Process_M16_1stPerson` | `−3 Mx q H; +3 My q V`, com gates de input | Ponto existente; razão 1. Sniper não justifica aplicar 3/4 ao M16. Preservar zoom e gates. |
| Modos runabout de primeira pessoa | Os seis `*_RUNABOUT` do dispatch, inclusive sniper/rocket, → `Process_1rstPersonPedOnPC` | `−3 Mx q H; +4 My q V` | Ponto existente; razão 0,75. O nome de arma sozinho não identifica a rotina. |
| Rocket/heat-seeking fora de runabout | `ROCKETLAUNCHER` e `ROCKETLAUNCHER_HS` → `Process_Rocket` | `−3 Mx q H; +4 My q V` | Ponto existente; razão 0,75. Preservar o ramo de gamepad e seleção heat-seeking. |
| Terceira pessoa de carro/moto/barco | `BEHINDCAR`, `CAM_ON_A_STRING`, `BEHINDBOAT` → `Process_FollowCar_SA` em [PC-CAM] | No ramo mouse look autorizado: `−2 Mx q H; +2 My q H`; depois há multiplicador comum por veículo e operações automáticas | Sem redirecionamento. Não há defeito de referência X/Y demonstrado. Mouse steering/flying e botão de mouse look alteram qual ramo executa. |
| Primeira pessoa de veículo e wheel cam | `1STPERSON` → `Process_1stPerson`; `WHEELCAM` → `Process_WheelCam` | Orientação/matrizes do veículo e regras próprias; não se comprovou o mesmo bloco direto dos cinco pontos | Sem cobertura nova; não reutilizar contrato de primeira pessoa ped pelo nome. |
| Fixed, attach, flyby, editor, cinematográfica/idle, duas pessoas | Dispatch tem rotinas próprias; [GR-IDLE] acrescenta seleção/slerp/zoom automáticos | Sem uma fórmula mouse comum comprovada | Sem normalização prometida; manter comportamento nativo. |
| Espectador SA-MP/open.mp, câmera de script ou de outro mod | Não há `SPECTATOR` único no enum stock consultado [GR-MODES]; a câmera final pode ser movida por scripts/clientes e usar mais de um modo | Desconhecida até observar o caminho efetivo do cliente e o ponto de aplicação | Não inferir rotina pelo rótulo “spectator”, pelo alvo observado ou por um ID isolado. Somente contratos já reconhecidos continuam elegíveis. |

O dispatch acima foi lido em [PC-CAM], linhas 10151–10265; as fórmulas padrão a pé nas linhas 11647–11705 e de veículo nas linhas 12172–12324. Esses números são localizadores na revisão fixada, não offsets do jogo. [GR-CAM] ainda declara FollowPed_SA, FollowCar_SA, AimWeapon e M16 como não revertidos/stubs: não serve como prova independente de suas fórmulas. [SDK] confirma layout e referências, mas não executa o dispatch. A reconstrução PC complementa a prova histórica dos cinco pontos; não substitui desassemblagem e contratos locais para criar novos patches.

## Zoom, mira e resposta automática

[PC-CAM] AimWeapon seleciona FOV desejado por arma e aproxima o FOV com timestep fora da transformação direta mouse. O ramo de lock-on precede o de mouse e move os ângulos para o alvo; o de gamepad possui produtos quadráticos e filtros próprios. Inverter essa separação atribuiria movimento automático aos counts. As tabelas de pitch variam com a pé, bike/carro e melee. A câmera padrão a pé também pode substituir o deslocamento de pitch durante fade-in, embora seu ramo direto normal seja equilibrado.

M16/sniper usa produtos 3/3 e zera os inputs quando controles estão desabilitados, `JustOutOfFrontEnd` está ativo ou timestep não é positivo. FOV do sniper é limitado a 15–70 graus e da câmera fotográfica a 3–70 no caminho consultado. Zoom e bump temporal continuam separados. O retorno do frontend pode descartar input por intenção do jogo; conservar counts na captura não equivale a forçar aplicação angular durante um gate.

Em veículos, [PC-CAM] distingue mouse look de mouse steering/flying, timer de retorno, limites, inclinação e seguimento automático. Há um multiplicador de stick comum aos dois eixos depois do bloco mouse, além de correções específicas de pitch e veículo. A igualdade 2:2 descreve o ramo direto e não promete que a imagem final gire da mesma forma em todo carro, terreno ou frame.

[WF-DRAW] mantém FOV base e convertido, além de fatores em espaço tangente. Isso altera enquadramento e pixels por ângulo. Não é evidência de que se deva inserir `aspect/(4/3)` nos counts ou no escalar. Uma intervenção global em timestep/FOV também mudaria zoom, scripts e movimento automático.

## Frontend, foco e transições

[PC-FRONT] mantém o slider horizontal como referência e salva a preferência; [GR-FRONT] mantém coordenadas de cursor, hitboxes, cliques, wheel e mapa em fluxos de frontend. O estado de inversão muda fora do menu em [PC-PAD]. Não é seguro escalar globalmente os deltas DirectInput para tentar alcançar todas as câmeras: a ação também alcançaria UI e consumidores de outra semântica, exigiria resíduos fracionários e interferiria em componentes que já escalam a entrada.

`ClearMouseHistory`, aquisição/reaquisição e retorno do frontend são fronteiras observáveis nas fontes; [GR-TRANSITION] e [PC-CAM] mostram que o resultado exibido mistura posição, alvo, up e FOV durante interpolação. O sinal da inversão, câmera de origem/destino, flags de controle, FOV e limites precisam constar do contexto da medição. Amostras coletadas entre início e fim de uma transição não constituem o mesmo contexto linear de um teste estacionário.

O foco de Windows é outra fronteira. SDL, GLFW e DirectXTK fornecem comparações de relativo/absoluto, captura/clipping e reset, mas a autoridade da API é Microsoft. `RegisterRawInputDevices` tem ownership por classe/processo: outro ASI pode substituir o registro. [MS-RAW] exige tratar o evento do `WM_INPUT` já retirado com `GetRawInputData` e só então drenar os restantes; ler buffer não devolve o evento já retirado. Lotes precisam manter bounds e progresso de controles/foco/hotplug. Nenhuma câmera nova justifica reduzir as proteções de foco ou reentregar backlog encerrado.

## Compatibilidade que requer teste real

SilentPatch troca referências verticais para H e tem patches de fade-in; a coincidência do escalar não prova que o fluxo anterior ao bloco permaneceu equivalente. Os contratos do plugin são locais, não verificadores da função inteira nem monitores contínuos de escritores externos. Restauração deve tocar somente operandos ainda próprios; estado de cobertura é o último planejamento observado, não integridade em tempo real.

Na revisão atual de [WF-PAD], `UpdateModernAim` produz valores em `NewMouseState` a partir de stick, timestep, H/V e FOV. A entrada pode, portanto, ser sintética e adicionada depois da entrega DirectInput. Sua fórmula de scope usa pitch 4; isso não altera a evidência PC M16 3/3. SensFix pode mudar a transformação que esse mod tentou inverter. É uma hipótese concreta de interação a exercitar, não uma regressão reproduzida nem motivo para trocar o coeficiente do plugin. Fazer teste separado com mouse físico e controle, ativação modern layout, aim/sniper e combinações de SensFix.

Ultimate-ASI-Loader tem carregamento em DllMain ou posterior e callback InitializeASI. Nenhuma política de um loader certifica outro ASI. MinHook e Detours ilustram contratos distintos de suspensão/transação; introduzir um hook de câmera apenas para medir exigiria prova adicional de ABI x86, relocação, lifetime, ownership e conflitos. Não foi introduzido nesta pesquisa.

## Revisão do desenho e fronteira segura

O desenho incremental aprovado preserva as fronteiras adequadas: cinco contratos por rotina; counts intactos; cálculo a partir da referência original; nenhum fator global FPS/aspect; fallback para caminhos desconhecidos; diagnóstico opcional limitado. A correção numérica deve validar o **target float final depois da razão de cada rotina**, incluindo underflow/overflow e NaN/Inf, e não publicar saída parcial em falha. A correção de concorrência deve impedir que relatórios em voo atravessem a época encerrada de um consumidor. Estas são condições do desenho; a evidência dos testes e da implementação fica no relatório da 0.9, não nesta pesquisa de fonte.

O risco de cobertura permanece explícito: os multiplicadores personalizados não alcançam a câmera padrão nem o mouse look veicular sem patch próprio. Apresentar esses modos como “corrigidos pela Camera Engine” seria incorreto. Eles já são equilibrados no ramo direto observado e continuam com sensibilidade nativa. Manter esse limite é a decisão recomendada para a 0.9.

Se for necessário ampliar multiplicadores em uma etapa posterior, começar por **um** ramo padrão a pé, tratando-o como caminho distinto 1:1, e depois investigar veículos separadamente. Antes de qualquer escrita, exigir:

1. Captura/desassemblagem PC legalmente obtida que identifique entrada, gates, cada leitura H, ramo/join e atualização dos ângulos. Nomes, referências soltas e fonte reconstruída não bastam.
2. Contrato local próprio que rejeite detours, instruções truncadas/embutidas, referências ambíguas e variantes não reconhecidas; preservar a referência original sem realimentação. Atualizar ambos os usos H com ownership próprio, sem escrever H global.
3. Testes independentes dos fragmentos reais, falha de validação sem escrita, rollback/restauração, matemática e float final; depois qualificação MSVC x86 e jogo. Não transpor 0,75/0,625 para ramos 1:1.
4. Observação antes/depois da rotina em uma fronteira de diagnóstico validada, correlacionada ao pacote entregue e ao contexto. O trace atual `phase=directinput_delivery` não mede resultado pós-câmera.
5. Matriz nativa com a pé→aim→sniper→veículo→menu→retorno, troca rápida de arma, inversão, zoom/FOV, pausa, perda de foco, reaquisição, steering/flying e outros ASIs. Para espectador, incluir cliente/build/modo efetivo e câmera controlada por script. Um caminho desconhecido deve permanecer nativo.

Não adicionar um ponto novo só para dar cobertura a uma linha da matriz. Se o benefício for apenas documentar que o ramo já é equilibrado, nenhuma escrita é necessária.

## Medição e gates de aceitação

Separar as propriedades: conservação/coerência de counts no pipeline; ganho angular do ramo direto; projeção/enquadramento; latência de software instrumentada; latência física. QPC mede intervalos entre eventos de software e requer frequência/conversão corretas. PresentMon possui eventos de apresentação, entrada e opções de instrumentação/hardware, porém seus campos disponíveis não demonstram sozinhos que determinado count causou determinado pixel. Registrar NA/ausência e o provedor efetivo; não preencher métricas físicas com medidas dos doubles.

Repetir trajetórias X, Y, diagonal e sinais em contexto estacionário; depois testar transições explicitamente. Registrar H/V/FOV, rotina, gates, resolução/aspect, FPS, flags do plugin, outros ASIs e direção da inversão. Durante clamps/fades/zoom registrar a mudança de contexto; não afirmar invariância pelo total final de yaw/pitch sem separar contribuições automáticas.

A pesquisa não executou GTA SA, SA-MP, open.mp, Windows/MSVC ou hardware. O mapa é uma base de investigação e revisão do desenho. Estabilidade no jogo, câmera de espectador, comportamento de outros ASIs e ganhos físicos continuam gates manuais; nenhum resultado sintético os substitui.

[PC-CAM]: https://github.com/Almamu/gtasa-pc-matching/blob/5e95ce116f7fba1746d191751117ec43a7100673/src/Game/Core/Camera.cpp
[PC-PAD]: https://github.com/Almamu/gtasa-pc-matching/blob/5e95ce116f7fba1746d191751117ec43a7100673/src/Game/Core/Pad.cpp
[PC-FRONT]: https://github.com/Almamu/gtasa-pc-matching/blob/5e95ce116f7fba1746d191751117ec43a7100673/src/Game/FrontEnd/Frontend.cpp
[GR-CAM]: https://github.com/gta-reversed/gta-reversed/blob/7beed6d04dc4a113dcce06e096c1d432882896de/source/game_sa/Cam.cpp
[GR-PAD]: https://github.com/gta-reversed/gta-reversed/blob/7beed6d04dc4a113dcce06e096c1d432882896de/source/game_sa/Pad.cpp
[GR-MODES]: https://github.com/gta-reversed/gta-reversed/blob/7beed6d04dc4a113dcce06e096c1d432882896de/source/game_sa/Enums/eCamMode.h
[GR-IDLE]: https://github.com/gta-reversed/gta-reversed/blob/7beed6d04dc4a113dcce06e096c1d432882896de/source/game_sa/IdleCam.cpp
[GR-TRANSITION]: https://github.com/gta-reversed/gta-reversed/blob/7beed6d04dc4a113dcce06e096c1d432882896de/source/game_sa/Camera.cpp
[GR-FRONT]: https://github.com/gta-reversed/gta-reversed/blob/7beed6d04dc4a113dcce06e096c1d432882896de/source/game_sa/Frontend/MenuManager_Input.cpp
[SDK]: https://github.com/DK22Pac/plugin-sdk/blob/15f15b60bbf74c106e1b496ff92c98764abf4605/plugin_sa/game_sa/CCam.h
[WF-DRAW]: https://github.com/ThirteenAG/WidescreenFixesPack/blob/b5d02d54acfdb73c80f9052a1d63cf1734630cc3/source/GTASA.FusionFix/Draw.ixx
[WF-PAD]: https://github.com/ThirteenAG/WidescreenFixesPack/blob/b5d02d54acfdb73c80f9052a1d63cf1734630cc3/source/GTASA.FusionFix/Pad.ixx
[MS-RAW]: https://github.com/MicrosoftDocs/win32/blob/bc82a65f74ef2c4f2f44a3d7db5f7cfebfdc3583/desktop-src/inputdev/about-raw-input.md
