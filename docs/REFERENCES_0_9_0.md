# Referências verificadas — 0.9.0-dev

Pesquisa de 2026-12-03 UTC, tarefa 3 do plano aprovado. Foram consultados os 12 repositórios solicitados, os dois espelhos oficiais Microsoft e o complemento PC já usado na 0.8.0. Os metadados dos 15 repositórios e os 61 arquivos selecionados estavam acessíveis; os endpoints sem release publicada retornaram ausência de release. Metadados foram obtidos com `gh api repos/OWNER/REPO`, `commits/DEFAULT_BRANCH`, `releases/latest` e `git/trees/SHA?recursive=1`; cada arquivo foi buscado por `contents/PATH?ref=SHA`. Não houve clone integral nem execução de código externo. Os arquivos foram lidos por seções pertinentes, não auditados integralmente.

O HEAD da branch padrão foi fixado **antes** das leituras. A coluna release é a resposta do endpoint `releases/latest` no momento da consulta, não prova de que a branch padrão corresponda à release, nem de uma versão única de todos os projetos do monorepo. Ausência de release não significa indisponibilidade da fonte. SHAs identificam referências públicas; nenhum gate por hash/versão do executável GTA foi introduzido.

Nenhuma implementação, mesmo de licença permissiva, foi copiada nesta pesquisa. Nenhuma dependência, binário, novo endereço ou hook foi acrescentado. Fontes GPL e sem licença explícita foram usadas somente para investigar fatos de interoperabilidade. Os avisos de redistribuição e o vendor existentes continuam em `THIRD_PARTY_NOTICES.md`, `licenses/` e `baseline/`. O mapa e os limites estão em [CAMERA_PATHS_0_9_0.md](CAMERA_PATHS_0_9_0.md).

## Disponibilidade, branch, revisão e licença

A licença abaixo foi conferida no arquivo real listado no registro; não se tratou `NOASSERTION`/`null` como autorização.

| Repositório disponível | Branch padrão | HEAD consultado | Release mais recente informada pela API | Licença conferida |
|---|---|---|---|---|
| [gta-reversed/gta-reversed](https://github.com/gta-reversed/gta-reversed) | `master` | `7beed6d04dc4a113dcce06e096c1d432882896de` | `sem release publicada no endpoint` | Não encontrada; somente consulta |
| [DK22Pac/plugin-sdk](https://github.com/DK22Pac/plugin-sdk) | `master` | `15f15b60bbf74c106e1b496ff92c98764abf4605` | `sem release publicada no endpoint` | zlib |
| [CookiePLMonster/SilentPatch](https://github.com/CookiePLMonster/SilentPatch) | `dev` | `74976544adc196fa664831ddc59778e684cf6af0` | `1.1-BUILD34.1-SA` | MIT |
| [ThirteenAG/WidescreenFixesPack](https://github.com/ThirteenAG/WidescreenFixesPack) | `master` | `b5d02d54acfdb73c80f9052a1d63cf1734630cc3` | `gta3` | GPL-3.0; somente consulta |
| [ThirteenAG/Ultimate-ASI-Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader) | `master` | `336e10bf0e20e9f667d397211f62465e0627ebd5` | `v10.1.1` | MIT |
| [sonochiwa/sa-high-polling-rate-fix](https://github.com/sonochiwa/sa-high-polling-rate-fix) | `main` | `9daf019bce179c82b39208af2da0ed8e9458e1dd` | `v1.0.7` | MIT |
| [libsdl-org/SDL](https://github.com/libsdl-org/SDL) | `main` | `0504f9331e012293ac0ae6944726c52cc9082cd8` | `release-3.4.22` | zlib |
| [glfw/glfw](https://github.com/glfw/glfw) | `master` | `92dcf4ce74f2e2554a98fea09be7c705c17daa5a` | `3.5.1` | zlib |
| [microsoft/DirectXTK](https://github.com/microsoft/DirectXTK) | `main` | `e6612353f64301c4f358ef8af0c39b58de40fe49` | `may2026` | MIT |
| [TsudaKageyu/minhook](https://github.com/TsudaKageyu/minhook) | `master` | `1e2fe868bfae031db0013b4a51b73bd294ec23d6` | `v1.3.4` | BSD-2-Clause, incluindo avisos HDE |
| [microsoft/Detours](https://github.com/microsoft/Detours) | `main` | `54a54ac3c6f016a81d0f294da6104a0942abb5b0` | `v4.0.1` | MIT |
| [GameTechDev/PresentMon](https://github.com/GameTechDev/PresentMon) | `main` | `8b8fe2f98887d1647070fe8e52e9d7af6a0bd805` | `v2.6.0` | MIT |
| [MicrosoftDocs/win32](https://github.com/MicrosoftDocs/win32) | `docs` | `bc82a65f74ef2c4f2f44a3d7db5f7cfebfdc3583` | `sem release publicada no endpoint` | CC-BY-4.0 texto; MIT exemplos |
| [MicrosoftDocs/sdk-api](https://github.com/MicrosoftDocs/sdk-api) | `docs` | `656e9656bfaef34dd29cd7ee9e1146aec17e924c` | `sem release publicada no endpoint` | CC-BY-4.0 texto; MIT exemplos |
| [Almamu/gtasa-pc-matching](https://github.com/Almamu/gtasa-pc-matching) | `main` | `5e95ce116f7fba1746d191751117ec43a7100673` | `sem release publicada no endpoint` | GPL-3.0; somente consulta |

Para WidescreenFixesPack, a resposta `gta3` é uma release de outro alvo e não uma versão de GTASA.FusionFix. Detours README declara 4.0.1. A baseline autorizada do high-polling-rate-fix permanece v1.0.7. Não se atualizou nenhuma dependência para as revisões pesquisadas.

## Conclusões por referência

### gta-reversed/gta-reversed

Cam.cpp confirma os ramos diretos de primeira pessoa ped/rocket, mas FollowPed_SA, FollowCar_SA, AimWeapon e M16 continuam delegados ao jogo/stubs. Camera.cpp descreve StartTransition; Frontend separa cursor, mapa, botões e menu. Pad.cpp tem ramos DirectInput e SDL3: a adaptação SDL3 não é prova da implementação original PC. README e árvore completa foram inspecionados: API license=null e nenhum arquivo de licença foi encontrado na árvore; isto não concede licença de cópia.

### DK22Pac/plugin-sdk

CCam/CCamera fornecem layouts, modo, Alpha/Beta/FOV, stride e referências H/V. Declarações e endereços não demonstram o fluxo aritmético. Nenhuma dependência Plugin-SDK foi acrescentada.

### CookiePLMonster/SilentPatch

A seção Y axis sensitivity fix redireciona referências verticais para H; não elimina diferenças 3:4/2,5:4. A seção de fade-in modifica o fluxo de FollowPed, mostrando por que compatibilidade não se reduz ao valor do escalar.

### ThirteenAG/WidescreenFixesPack

Somente GTASA.FusionFix clássico foi consultado. Draw separa FOV base/renderizado e conversão de perspectiva. Camera é principalmente layout, não prova do dispatch completo. Pad::UpdateModernAim sintetiza NewMouseState a partir de stick e usa H/V/FOV no cálculo inverso: modifica a entrada depois de DirectInput. Sua hipótese de pitch 4 para scope não substitui a evidência PC M16 3:3. Exigir teste de composição com SensFix. Nenhum código GPL importado.

### ThirteenAG/Ultimate-ASI-Loader

DllMain, DontLoadFromDllMain e InitializeASI têm caminhos distintos; o conjunto g_initialized limita chamadas de inicialização por módulo. Preservar worker/pinning/lifetime existentes; isto não certifica unload nem loader lock de qualquer combinação.

### sonochiwa/sa-high-polling-rate-fix

URL corrigida/autorizada. v1.0.7 é a baseline histórica: acumuladores por slot, aquisição/reset, latch e entrega DirectInput. A leitura atual reconfirma a origem, sem substituir a sincronização/coerência/gates já ampliados no ModernInputFix. ZIP/vendor/licenças existentes preservados.

### libsdl-org/SDL

WIN_PollRawInput exemplifica GetRawInputBuffer, armazenamento reutilizado e header WOW64 +8. Seu loop de crescimento/drenagem é política SDL, não contrato de bounded latency do plugin. Manter decoder próprio e budgets.

### glfw/glfw

Win32 distingue raw mouse motion/cursor disabled, aquisição por GetRawInputData, absoluto/relativo e liberação/restauração do cursor ao perder/ganhar foco. input.c entrega coordenadas virtuais finitas. Não usar como prova de ownership de uma biblioteca ASI dentro do processo do jogo.

### microsoft/DirectXTK

Mouse::ProcessMessage separa WM_ACTIVATE(APP), estado relativo/absoluto e soma counts somente em foco/modo relativo. Bom comparador de lifecycle; não é substituto dos consumidores independentes e do contrato COM do plugin.

### TsudaKageyu/minhook

API GitHub devolve NOASSERTION; LICENSE.txt real contém as duas condições BSD e avisos separados MinHook/HDE32/HDE64. hook.c Freeze/Unfreeze/ProcessThreadIPs, trampoline.c e decoder HDE32 foram consultados. Não atualizar vendor nem assumir que suspensão/relocação de hooks prova um novo ponto mid-function.

### microsoft/Detours

README identifica fonte 4.0.1; LICENSE e LICENSE.md são MIT. Transações, DetourUpdateThread e sample simple distinguem enlistment de threads e commit. É comparação de ownership/instalação, sem trocar MinHook nem copiar o bootstrap do sample.

### GameTechDev/PresentMon

ETW e eventos D3D9/DXGI separam apresentação, CPU/GPU/display e campos de entrada. A documentação oferece métricas de input e caminhos com instrumentação/hardware específicos; um CSV válido não prova automaticamente movimento físico→pixel nem ângulo por count. Registrar campos NA, condições e limites do provedor; não equiparar QPC do plugin a sensor/photon.

### MicrosoftDocs/win32

Fonte oficial alternativa ao learn.microsoft.com bloqueado neste trabalho. About/Using Raw Input documentam leitura individual do WM_INPUT já retirado, seguida da fila restante; o exemplo de polling periódico tem restrição explícita com device-change. QPC mede intervalos no mesmo sistema e não é relógio UTC/sensor.

### MicrosoftDocs/sdk-api

GetRawInputBuffer devolve quantidade de estruturas e remove as mensagens correspondentes; pcbSize não é contador de bytes produzidos. WOW64 exige layout/alinhamento de 8. GetRawInputData devolve bytes do evento individual. RegisterRawInputDevices permite somente uma janela por classe/processo e alerta sobre interferência por bibliotecas. QueryPerformanceCounter documenta ticks/intervalos. A árvore recursiva da API foi truncada: os quatro caminhos conhecidos foram consultados diretamente no SHA, sem inferir ausência pelo resultado truncado.

### Almamu/gtasa-pc-matching

Complemento PC necessário porque gta-reversed mantém stubs. Camera.cpp contém dispatch, FollowPed_SA, FollowCar_SA, aim, M16, zoom e interpolação. Pad/Frontend confirmam conversão de counts, inversão fora do menu, limpeza e slider horizontal. É reconstrução pública, não captura do executável em execução. Consulta factual sem importar código GPL; não introduz novos offsets/hooks.

## Comparação com a evidência 0.8.0

`validation/0.8.0/references.json` e `TECHNICAL_REFERENCES.md` foram o ponto de partida, sem reescrever a proveniência histórica. Nos arquivos em comum, a conferência de bytes reconfirmou gta-reversed, Plugin-SDK, SilentPatch, upstream high-polling-rate, SDL, MinHook e as páginas Microsoft. Revisões padrão de WidescreenFixesPack, Ultimate-ASI-Loader, SDL e PC matching avançaram desde a pesquisa anterior; alguns arquivos continuaram idênticos.

Mudanças de conteúdo nos arquivos em comum: `GTASA.FusionFix/Pad.ixx`, `loader/plugins/plugins.cpp` e PC `Camera.cpp`. A diferença de SHA-256 em DirectXTK `Src/Mouse.cpp` **no mesmo commit** é somente fim de linha: o blob API tem LF (`46fe6bda2829cbf681f332a3e7f344d387b03d680e5fa18cccf03c639320fce9`); converter esses mesmos bytes para CRLF reproduz exatamente o hash histórico `82ad11f9cfc653a976c05e7de1aef707dba5e204ad2c24ee606571069836fac5`. O blob Git é `2a01a6340902bfc5ab08627d87481af8c41519ba`. Não foi atribuída mudança semântica a essa conversão.

A desassemblagem histórica PC fixada em `86abee59e75033dc1fcc2749d833b78f7c81f6c6` continua evidência herdada dos cinco contratos, conforme manifesto 0.8; não foi baixada novamente nesta tarefa. O C++ PC corrente complementa o mapa, sem converter comentários/reconstruções em prova de um novo patch.

## Registro dos arquivos efetivamente consultados

Cada link fixa o commit da tabela. SHA-256 calculado sobre os bytes decodificados do campo base64 da API, sem conversão de newline. A coluna comparação refere-se somente a arquivos já registrados no manifesto 0.8; “novo registro” não implica arquivo novo no upstream. Nenhuma árvore externa foi incluída na distribuição.

### Arquivos — gta-reversed/gta-reversed

| Arquivo no commit fixado | SHA-256 dos bytes API | Comparação 0.8 |
|---|---|---|
| [README.md](https://github.com/gta-reversed/gta-reversed/blob/7beed6d04dc4a113dcce06e096c1d432882896de/README.md) | `bd91b0033079609577f59e02dc7609910c0b4e5ac737fcb55b01b2f4811bb1be` | novo registro |
| [source/game_sa/Cam.cpp](https://github.com/gta-reversed/gta-reversed/blob/7beed6d04dc4a113dcce06e096c1d432882896de/source/game_sa/Cam.cpp) | `bbdff0d0f8124e863ed6ff2eb65c67bbe0a0af814950ecb2ab6f52f28d3ab46a` | idêntico |
| [source/game_sa/Camera.cpp](https://github.com/gta-reversed/gta-reversed/blob/7beed6d04dc4a113dcce06e096c1d432882896de/source/game_sa/Camera.cpp) | `5da8818d75d6c190f76651150dd517afb4dd718159d0cd2d88c097373b919a06` | idêntico |
| [source/game_sa/Pad.cpp](https://github.com/gta-reversed/gta-reversed/blob/7beed6d04dc4a113dcce06e096c1d432882896de/source/game_sa/Pad.cpp) | `d8e5c02e9c9b787cbdb96a15aadc8a200495385887e56635f07adbfb2901a1d9` | idêntico |
| [source/game_sa/Enums/eCamMode.h](https://github.com/gta-reversed/gta-reversed/blob/7beed6d04dc4a113dcce06e096c1d432882896de/source/game_sa/Enums/eCamMode.h) | `82928bdc33732dd2a300e295f7b449dd8bb5764fdc79136e111fbe33912e28b9` | novo registro |
| [source/game_sa/Frontend/MenuManager_Input.cpp](https://github.com/gta-reversed/gta-reversed/blob/7beed6d04dc4a113dcce06e096c1d432882896de/source/game_sa/Frontend/MenuManager_Input.cpp) | `2b8a1b1b1500d2494f59d70ebe65bfb810adb972035110f841354fdd803b57b1` | novo registro |
| [source/game_sa/Frontend/MenuManager_Process.cpp](https://github.com/gta-reversed/gta-reversed/blob/7beed6d04dc4a113dcce06e096c1d432882896de/source/game_sa/Frontend/MenuManager_Process.cpp) | `808b0d755b9a426bd2319edffe26b299a8e37a0c7a51b8ec3eb2ffe4cdaeb226` | novo registro |
| [source/game_sa/IdleCam.cpp](https://github.com/gta-reversed/gta-reversed/blob/7beed6d04dc4a113dcce06e096c1d432882896de/source/game_sa/IdleCam.cpp) | `f64f8b3e0e333cbf070feb3715003a38b3996ffef6da510db25f8420abe69fe6` | novo registro |

### Arquivos — DK22Pac/plugin-sdk

| Arquivo no commit fixado | SHA-256 dos bytes API | Comparação 0.8 |
|---|---|---|
| [LICENSE](https://github.com/DK22Pac/plugin-sdk/blob/15f15b60bbf74c106e1b496ff92c98764abf4605/LICENSE) | `c097c542f5f806378e28e3866af83ea1692ae1f0026bcf5bff4b6637254f22fc` | idêntico |
| [plugin_sa/game_sa/CCam.h](https://github.com/DK22Pac/plugin-sdk/blob/15f15b60bbf74c106e1b496ff92c98764abf4605/plugin_sa/game_sa/CCam.h) | `bb2395600b4b9533b84b41f3984e02f03645f5fdb690149ff4fe7815065bb230` | idêntico |
| [plugin_sa/game_sa/CCamera.h](https://github.com/DK22Pac/plugin-sdk/blob/15f15b60bbf74c106e1b496ff92c98764abf4605/plugin_sa/game_sa/CCamera.h) | `4f5f4acd391451f76b0295d09a3dfe39f457e2c7d74c70ef5f9e1f8924f13f76` | idêntico |
| [plugin_sa/game_sa/CCamera.cpp](https://github.com/DK22Pac/plugin-sdk/blob/15f15b60bbf74c106e1b496ff92c98764abf4605/plugin_sa/game_sa/CCamera.cpp) | `5d68435989ff6a813e863b1148482bac4ee2b32c5c53c498ee1470cb9ffb42e2` | idêntico |

### Arquivos — CookiePLMonster/SilentPatch

| Arquivo no commit fixado | SHA-256 dos bytes API | Comparação 0.8 |
|---|---|---|
| [LICENSE](https://github.com/CookiePLMonster/SilentPatch/blob/74976544adc196fa664831ddc59778e684cf6af0/LICENSE) | `24aeff80a8dab805c2f455cae59e56af12637e50b404ab31988b7024e6dc2c63` | idêntico |
| [SilentPatchSA/SilentPatchSA.cpp](https://github.com/CookiePLMonster/SilentPatch/blob/74976544adc196fa664831ddc59778e684cf6af0/SilentPatchSA/SilentPatchSA.cpp) | `49929176aa8fba715b1064cea6a895f0977482e696744796f8ddca2f33744138` | idêntico |

### Arquivos — ThirteenAG/WidescreenFixesPack

| Arquivo no commit fixado | SHA-256 dos bytes API | Comparação 0.8 |
|---|---|---|
| [license](https://github.com/ThirteenAG/WidescreenFixesPack/blob/b5d02d54acfdb73c80f9052a1d63cf1734630cc3/license) | `e57f1c320b8cf8798a7d2ff83a6f9e06a33a03585f6e065fea97f1d86db84052` | idêntico |
| [source/GTASA.FusionFix/Camera.ixx](https://github.com/ThirteenAG/WidescreenFixesPack/blob/b5d02d54acfdb73c80f9052a1d63cf1734630cc3/source/GTASA.FusionFix/Camera.ixx) | `c61de423e32b8ff04b405677eebf9438184a5f437475797d628be04151383d01` | idêntico |
| [source/GTASA.FusionFix/Draw.ixx](https://github.com/ThirteenAG/WidescreenFixesPack/blob/b5d02d54acfdb73c80f9052a1d63cf1734630cc3/source/GTASA.FusionFix/Draw.ixx) | `9cb90ea17dfe7f473b572aebc15e1d213be99ab4aab27868aa70d9ac0cb388cf` | idêntico |
| [source/GTASA.FusionFix/Pad.ixx](https://github.com/ThirteenAG/WidescreenFixesPack/blob/b5d02d54acfdb73c80f9052a1d63cf1734630cc3/source/GTASA.FusionFix/Pad.ixx) | `b5fcf46a4b9affb3ade5d4c10595697b1a2ebe31bc0b8070ca18e1ad64a5491f` | conteúdo diferente; revisão avançou |

### Arquivos — ThirteenAG/Ultimate-ASI-Loader

| Arquivo no commit fixado | SHA-256 dos bytes API | Comparação 0.8 |
|---|---|---|
| [license](https://github.com/ThirteenAG/Ultimate-ASI-Loader/blob/336e10bf0e20e9f667d397211f62465e0627ebd5/license) | `ceca73c504e39084b0b80d2a437aea9988313d1915418d3c629c3e4a8313f5a1` | idêntico |
| [source/loader/main.cpp](https://github.com/ThirteenAG/Ultimate-ASI-Loader/blob/336e10bf0e20e9f667d397211f62465e0627ebd5/source/loader/main.cpp) | `a54eedd57223ce54c4c5314e9c026ca21bdb30ad6fbe09fe83d7a6269e785628` | idêntico |
| [source/loader/plugins/plugins.cpp](https://github.com/ThirteenAG/Ultimate-ASI-Loader/blob/336e10bf0e20e9f667d397211f62465e0627ebd5/source/loader/plugins/plugins.cpp) | `f4450f5974ba809ad0995223ea1abc12eaaf469b3c1c67e6d056b8552295fe14` | conteúdo diferente; revisão avançou |
| [source/loader/core/loader.cpp](https://github.com/ThirteenAG/Ultimate-ASI-Loader/blob/336e10bf0e20e9f667d397211f62465e0627ebd5/source/loader/core/loader.cpp) | `2dcb85089648c1110b2772436a38bdeb49f424287710ae626ed23f500d3b5da4` | idêntico |

### Arquivos — sonochiwa/sa-high-polling-rate-fix

| Arquivo no commit fixado | SHA-256 dos bytes API | Comparação 0.8 |
|---|---|---|
| [LICENSE](https://github.com/sonochiwa/sa-high-polling-rate-fix/blob/9daf019bce179c82b39208af2da0ed8e9458e1dd/LICENSE) | `2e42a5bee0004ca202e05830b271052eaa331be4d917a024f78ddec8c32ba671` | idêntico |
| [src/raw_input.cpp](https://github.com/sonochiwa/sa-high-polling-rate-fix/blob/9daf019bce179c82b39208af2da0ed8e9458e1dd/src/raw_input.cpp) | `a061801f163d090559aab4d388bb52cdc98e501b09bb8abdab80ea46894bb5cd` | idêntico |
| [src/mouse_device.cpp](https://github.com/sonochiwa/sa-high-polling-rate-fix/blob/9daf019bce179c82b39208af2da0ed8e9458e1dd/src/mouse_device.cpp) | `f971039f9da0dbc6eff40d232e5fc6f17fa2fece0fca56a8a034c9c19d8eebd4` | idêntico |

### Arquivos — libsdl-org/SDL

| Arquivo no commit fixado | SHA-256 dos bytes API | Comparação 0.8 |
|---|---|---|
| [LICENSE.txt](https://github.com/libsdl-org/SDL/blob/0504f9331e012293ac0ae6944726c52cc9082cd8/LICENSE.txt) | `1c040b8271b37e5076359f8fd54240e371114112924d2df81ef87c7d6a1dfdfd` | idêntico |
| [src/video/windows/SDL_windowsevents.c](https://github.com/libsdl-org/SDL/blob/0504f9331e012293ac0ae6944726c52cc9082cd8/src/video/windows/SDL_windowsevents.c) | `294173ba3c13635f91e39c1ab56fafc95668a48fe1f02eec3017e42a9c40fd2a` | idêntico |

### Arquivos — glfw/glfw

| Arquivo no commit fixado | SHA-256 dos bytes API | Comparação 0.8 |
|---|---|---|
| [LICENSE.md](https://github.com/glfw/glfw/blob/92dcf4ce74f2e2554a98fea09be7c705c17daa5a/LICENSE.md) | `149704059b5d0bf551637e50042dd4de9c2cae921021f6636298911e3a5f9462` | novo registro |
| [src/win32_window.c](https://github.com/glfw/glfw/blob/92dcf4ce74f2e2554a98fea09be7c705c17daa5a/src/win32_window.c) | `5ea1a86581d09b62e0ca9553126179041110e173b8585db41a742f7d3240957d` | novo registro |
| [src/input.c](https://github.com/glfw/glfw/blob/92dcf4ce74f2e2554a98fea09be7c705c17daa5a/src/input.c) | `e4ef298eb7b6bdbfab20a25a9934ccfdaf08b464222074ffe43284ccf6043927` | novo registro |

### Arquivos — microsoft/DirectXTK

| Arquivo no commit fixado | SHA-256 dos bytes API | Comparação 0.8 |
|---|---|---|
| [LICENSE](https://github.com/microsoft/DirectXTK/blob/e6612353f64301c4f358ef8af0c39b58de40fe49/LICENSE) | `c2cfccb812fe482101a8f04597dfc5a9991a6b2748266c47ac91b6a5aae15383` | idêntico |
| [Src/Mouse.cpp](https://github.com/microsoft/DirectXTK/blob/e6612353f64301c4f358ef8af0c39b58de40fe49/Src/Mouse.cpp) | `46fe6bda2829cbf681f332a3e7f344d387b03d680e5fa18cccf03c639320fce9` | LF/CRLF; ver nota |

### Arquivos — TsudaKageyu/minhook

| Arquivo no commit fixado | SHA-256 dos bytes API | Comparação 0.8 |
|---|---|---|
| [LICENSE.txt](https://github.com/TsudaKageyu/minhook/blob/1e2fe868bfae031db0013b4a51b73bd294ec23d6/LICENSE.txt) | `d5c2224982b0b95a16b098a561335fa93f3eaf4d0aa964b7843edb986df78dc8` | idêntico |
| [src/hook.c](https://github.com/TsudaKageyu/minhook/blob/1e2fe868bfae031db0013b4a51b73bd294ec23d6/src/hook.c) | `3060d3c42f03a2f11324cbee95d853071757ed0fe4b1bc9eb5f0d8fc9e346a37` | idêntico |
| [src/trampoline.c](https://github.com/TsudaKageyu/minhook/blob/1e2fe868bfae031db0013b4a51b73bd294ec23d6/src/trampoline.c) | `aee88d109365cbbd91184f9bfb06be529ff7954bd6536b5a4a017cd178427831` | idêntico |
| [src/hde/hde32.c](https://github.com/TsudaKageyu/minhook/blob/1e2fe868bfae031db0013b4a51b73bd294ec23d6/src/hde/hde32.c) | `7749d5720abd98f3e2cbe7b17d02ecd9215f66917e8d9bd0af8a32b58a7e3657` | idêntico |

### Arquivos — microsoft/Detours

| Arquivo no commit fixado | SHA-256 dos bytes API | Comparação 0.8 |
|---|---|---|
| [LICENSE](https://github.com/microsoft/Detours/blob/54a54ac3c6f016a81d0f294da6104a0942abb5b0/LICENSE) | `7c77a44a8acd9b41fdc209864a8016b3d430b5d0e09309818d5b7444336df744` | novo registro |
| [LICENSE.md](https://github.com/microsoft/Detours/blob/54a54ac3c6f016a81d0f294da6104a0942abb5b0/LICENSE.md) | `b301808b732cfaa60df2b4b422d78cd97d2a15058b207e7e33f0535ba5170dd6` | novo registro |
| [README.md](https://github.com/microsoft/Detours/blob/54a54ac3c6f016a81d0f294da6104a0942abb5b0/README.md) | `3dd37ea61584e1d1e17bbfdc6160d19beb35c6771c90d04be5024f6d703c9b7a` | novo registro |
| [src/detours.cpp](https://github.com/microsoft/Detours/blob/54a54ac3c6f016a81d0f294da6104a0942abb5b0/src/detours.cpp) | `3c2c7238aff8ce5c407d48dddce2416ce16df93d47c023a34286a7fe46cdf995` | novo registro |
| [samples/simple/simple.cpp](https://github.com/microsoft/Detours/blob/54a54ac3c6f016a81d0f294da6104a0942abb5b0/samples/simple/simple.cpp) | `70af67d9e7a648090496ec08aa00ea2bc9fcddd91648e91092e901324b2df5cd` | novo registro |

### Arquivos — GameTechDev/PresentMon

| Arquivo no commit fixado | SHA-256 dos bytes API | Comparação 0.8 |
|---|---|---|
| [LICENSE.txt](https://github.com/GameTechDev/PresentMon/blob/8b8fe2f98887d1647070fe8e52e9d7af6a0bd805/LICENSE.txt) | `4c949341b1893c8c6ad82f7fb4eedf622cd1fd9c22a9af8f19b2dac19d1947b6` | novo registro |
| [README.md](https://github.com/GameTechDev/PresentMon/blob/8b8fe2f98887d1647070fe8e52e9d7af6a0bd805/README.md) | `be63d86941169b48555f18ce5c0cb53aedfebeef632b70aa5888a6007ba7095d` | novo registro |
| [README-ConsoleApplication.md](https://github.com/GameTechDev/PresentMon/blob/8b8fe2f98887d1647070fe8e52e9d7af6a0bd805/README-ConsoleApplication.md) | `070f94cdcbbb096677cbd6d2e72eed1a4016d1bbbb86091c278bc4b37226ba81` | novo registro |
| [PresentData/PresentMonTraceConsumer.hpp](https://github.com/GameTechDev/PresentMon/blob/8b8fe2f98887d1647070fe8e52e9d7af6a0bd805/PresentData/PresentMonTraceConsumer.hpp) | `b48ab8f26ea47d2d90583e164c4d66a77eaa7876bf94cd8d173355c99c8cef1c` | novo registro |

### Arquivos — MicrosoftDocs/win32

| Arquivo no commit fixado | SHA-256 dos bytes API | Comparação 0.8 |
|---|---|---|
| [LICENSE](https://github.com/MicrosoftDocs/win32/blob/bc82a65f74ef2c4f2f44a3d7db5f7cfebfdc3583/LICENSE) | `7183ef9749eb9b75e710a81a4c812a9405cc184f087500581a973e5929ac3f5e` | idêntico |
| [LICENSE-CODE](https://github.com/MicrosoftDocs/win32/blob/bc82a65f74ef2c4f2f44a3d7db5f7cfebfdc3583/LICENSE-CODE) | `91f7258203fd43ba6d6f7f72b644eaedee9e3430f035c053beb6f34052f045e2` | idêntico |
| [desktop-src/inputdev/using-raw-input.md](https://github.com/MicrosoftDocs/win32/blob/bc82a65f74ef2c4f2f44a3d7db5f7cfebfdc3583/desktop-src/inputdev/using-raw-input.md) | `709089bc5cdc1f1f78613ead32c407e0e23599eb976103a7b3bc002be4066aa3` | idêntico |
| [desktop-src/inputdev/about-raw-input.md](https://github.com/MicrosoftDocs/win32/blob/bc82a65f74ef2c4f2f44a3d7db5f7cfebfdc3583/desktop-src/inputdev/about-raw-input.md) | `e1b32333031c83def1a3d453047ee3984bd81a886bf8a20ad6058e72f82423a8` | idêntico |
| [desktop-src/SysInfo/acquiring-high-resolution-time-stamps.md](https://github.com/MicrosoftDocs/win32/blob/bc82a65f74ef2c4f2f44a3d7db5f7cfebfdc3583/desktop-src/SysInfo/acquiring-high-resolution-time-stamps.md) | `9940692898e96979ce2549155942d0ab2347aa50b925fe656c6c5c983fc9706a` | idêntico |

### Arquivos — MicrosoftDocs/sdk-api

| Arquivo no commit fixado | SHA-256 dos bytes API | Comparação 0.8 |
|---|---|---|
| [LICENSE](https://github.com/MicrosoftDocs/sdk-api/blob/656e9656bfaef34dd29cd7ee9e1146aec17e924c/LICENSE) | `7183ef9749eb9b75e710a81a4c812a9405cc184f087500581a973e5929ac3f5e` | idêntico |
| [LICENSE-CODE](https://github.com/MicrosoftDocs/sdk-api/blob/656e9656bfaef34dd29cd7ee9e1146aec17e924c/LICENSE-CODE) | `91f7258203fd43ba6d6f7f72b644eaedee9e3430f035c053beb6f34052f045e2` | idêntico |
| [sdk-api-src/content/winuser/nf-winuser-getrawinputbuffer.md](https://github.com/MicrosoftDocs/sdk-api/blob/656e9656bfaef34dd29cd7ee9e1146aec17e924c/sdk-api-src/content/winuser/nf-winuser-getrawinputbuffer.md) | `9a485644dc55a2bc464a82929729eb3f43f165545cd18750622108f3f8e87f87` | idêntico |
| [sdk-api-src/content/winuser/nf-winuser-getrawinputdata.md](https://github.com/MicrosoftDocs/sdk-api/blob/656e9656bfaef34dd29cd7ee9e1146aec17e924c/sdk-api-src/content/winuser/nf-winuser-getrawinputdata.md) | `f96918c0040fdc305be096ed8ffa183888860e6684ddb16f1ef856e1bea00546` | idêntico |
| [sdk-api-src/content/winuser/nf-winuser-registerrawinputdevices.md](https://github.com/MicrosoftDocs/sdk-api/blob/656e9656bfaef34dd29cd7ee9e1146aec17e924c/sdk-api-src/content/winuser/nf-winuser-registerrawinputdevices.md) | `7cb688fcd092e96ae20c5c7353459b294060e266d13543d51d40c04825589fd0` | idêntico |
| [sdk-api-src/content/profileapi/nf-profileapi-queryperformancecounter.md](https://github.com/MicrosoftDocs/sdk-api/blob/656e9656bfaef34dd29cd7ee9e1146aec17e924c/sdk-api-src/content/profileapi/nf-profileapi-queryperformancecounter.md) | `1ae7be17e4c853e9d85bb0afdfafc857eb945178d5102c7a2019e56d471a6664` | novo registro |

### Arquivos — Almamu/gtasa-pc-matching

| Arquivo no commit fixado | SHA-256 dos bytes API | Comparação 0.8 |
|---|---|---|
| [LICENSE](https://github.com/Almamu/gtasa-pc-matching/blob/5e95ce116f7fba1746d191751117ec43a7100673/LICENSE) | `3972dc9744f6499f0f9b2dbf76696f2ae7ad8af9b23dde66d6af86c9dfb36986` | idêntico |
| [src/Game/Core/Camera.cpp](https://github.com/Almamu/gtasa-pc-matching/blob/5e95ce116f7fba1746d191751117ec43a7100673/src/Game/Core/Camera.cpp) | `7db2728156c14e885f0ca045a6dc16602f5d056b0b46f4b63d0c40622f06eb44` | conteúdo diferente; revisão avançou |
| [src/Game/Core/Pad.cpp](https://github.com/Almamu/gtasa-pc-matching/blob/5e95ce116f7fba1746d191751117ec43a7100673/src/Game/Core/Pad.cpp) | `cee5df93e67314c53c9f9d72a82e05d4fcb1cca2777dbdabc2f40d829efc86ab` | idêntico |
| [src/Game/FrontEnd/Frontend.cpp](https://github.com/Almamu/gtasa-pc-matching/blob/5e95ce116f7fba1746d191751117ec43a7100673/src/Game/FrontEnd/Frontend.cpp) | `f1b0eb501b4a3a5de3d1d439232b08d17f2904b35297d2c5ecc030d42eafdd73` | novo registro |
| [src/Game/FrontEnd/Frontend_PC.cpp](https://github.com/Almamu/gtasa-pc-matching/blob/5e95ce116f7fba1746d191751117ec43a7100673/src/Game/FrontEnd/Frontend_PC.cpp) | `467f47244162055403ce5b678871e92d9c884fe59c58474459c0f128ac0a1a39` | novo registro |

## Reprodução e limites

Para repetir uma leitura sem depender da branch móvel: `gh api 'repos/OWNER/REPO/contents/PATH?ref=SHA'`; decodificar `content` base64 e calcular SHA-256 dos bytes. Branch/release podem mudar após a data; os links dos arquivos permanecem fixados. Para licença ausente, registrar a árvore completa e ausência observada, sem supor permissão. A árvore `sdk-api` truncada não serve como inventário exaustivo.

Esta é evidência de fonte/documentação. Não foram executados GTA SA, SA-MP, open.mp, smokes Windows nem PresentMon nesta pesquisa. A fonte não confirma a câmera ativa de um cliente multiplayer, instalação de hooks, compatibilidade entre ASIs ou ganho físico de latência. Os critérios para ampliar cobertura e medir câmera constam no documento de caminhos.
