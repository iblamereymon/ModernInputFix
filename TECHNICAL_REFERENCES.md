# Referências da 0.10.0-dev

A implementação desta etapa foi derivada do código/testes locais e dos contratos já fixados, sem copiar código externo nem adicionar dependências. A pesquisa upstream herdada (15 repositórios/61 arquivos, versões e licenças conferidas na 0.9) permanece em docs/REFERENCES_0_9_0.md; decisões de cobertura em docs/CAMERA_PATHS_0_9_0.md. Não se declara nova auditoria de upstream ou revalidação dos HEADs nesta etapa. Os pins 0.8/0.9 usados nos benchmarks são commits do ModernInputFix, não atualizações de dependências. WidescreenFix/PC matching GPL e gta-reversed sem licença explícita permanecem somente referências de interoperabilidade. O upstream correto é sonochiwa/sa-high-polling-rate-fix; MicrosoftDocs/win32 e sdk-api são espelhos oficiais registrados. Licenças/créditos originais e vendor permanecem inalterados. Detalhes da implementação independente e limites em docs/REPORT_0_10_0.md.

# Referências técnicas — 0.9.0-dev

A pesquisa atual, versões, licenças e arquivos efetivamente consultados estão em docs/REFERENCES_0_9_0.md. As decisões de cobertura estão em docs/CAMERA_PATHS_0_9_0.md. O upstream autorizado é sonochiwa/sa-high-polling-rate-fix. Nenhum código externo novo foi incorporado.

## Registro histórico da 0.8.0-dev

# Referências técnicas — ModernInputFix 0.8.0-dev

A pesquisa reaproveita TECHNICAL_REFERENCES 0.7 preservado em `docs/history/release_0_7_0`, confirma os arquivos reais das referências solicitadas e acrescenta desassemblagem PC suficiente para os três pontos prioritários. Foram registrados 17 revisões/grupos de fonte, com SHA-256 por arquivo analisado, em `validation/0.8.0/references.json`. Hashes identificam referências/artifacts; não existe identificação de executável GTA por hash no plugin.

Não se copiou implementação nova dos repositórios de pesquisa. O código original permanece MIT; upstream/HDE/MinHook e avisos preexistentes foram preservados. Os repositórios GPL e sem licença explícita não foram incorporados nem empacotados. Fatos de ABI/endereço/instrução e descobertas matemáticas foram usados para uma implementação independente de interoperabilidade. As fixtures x86 contêm somente fragmentos de teste montados independentemente, não funções completas do GTA ou código compilado desses repositórios.

## gta-reversed

- Repositório: https://github.com/gta-reversed/gta-reversed
- Commit efetivamente analisado: `7beed6d04dc4a113dcce06e096c1d432882896de`
- Licença: No explicit root license found; reference only
- Arquivos: `source/game_sa/Cam.cpp`; `source/game_sa/Pad.cpp`; `source/game_sa/MouseControllerState.h`; `source/game_sa/Camera.cpp`; `source/game_sa/Timer.cpp`.

CCam::Process_1rstPersonPedOnPC/Process_Rocket: −3/+4, FOV/80, gamepad separado. Aim/Follow legado/M16 continuam stubs, insuficientes como única prova. CPad copia/inverte counts; não há timestep no deslocamento do mouse.

## plugin-sdk

- Repositório: https://github.com/DK22Pac/plugin-sdk
- Commit efetivamente analisado: `15f15b60bbf74c106e1b496ff92c98764abf4605`
- Licença: zlib
- Arquivos: `plugin_sa/game_sa/CCamera.cpp`; `plugin_sa/game_sa/CCamera.h`; `plugin_sa/game_sa/CCam.h`; `plugin_sa/game_sa/CTimer.cpp`; `LICENSE`.

Confirma H=0xB6EC1C, V=0xB6EC18, CCamera/CCam, mode +0x0C, pitch +0xAC, FOV +0xB4, yaw +0xBC, stride 0x238, timestep 0xB7CB5C e frame 0xB7CB4C. Fatos usados, sem dependência de Plugin-SDK adicionada.

## SilentPatch

- Repositório: https://github.com/CookiePLMonster/SilentPatch
- Commit efetivamente analisado: `74976544adc196fa664831ddc59778e684cf6af0`
- Licença: MIT
- Arquivos: `SilentPatchSA/SilentPatchSA.cpp`; `LICENSE`.

Os cinco operandos publicados apontam para o escalar horizontal. Isso corrige uma referência, mas não prova normalização dos coeficientes 3:4 ou 2,5:4. Redirecionamento all-H reconhecido por ponto; código/constantes alterados ficam fora da guarda angular. Nenhum algoritmo novo importado.

## sa-high-fps-fixes

- Repositório: https://github.com/sonochiwa/sa-high-fps-fixes
- Commit efetivamente analisado: `7c3d8652e8275a8dd0782b56a4108d7c40e82b1c`
- Licença: MIT
- Arquivos: `src/camera/aim_camera.cpp`; `src/camera/follow_camera.cpp`; `src/game/sites/camera.h`; `src/core/timestep.cpp`; `LICENSE`.

BeginAimTimeStepGuard/HookedProcessAimWeapon e FollowPedCameraRateThunk alteram agenda/seguimento e protegem zoom com timestep real. Divisor max(1,timestep) afeta câmera automática; não é justificativa para compensar counts diretos. Guardas globais de tempo não copiadas.

## sa-aspect-ratio-fixes

- Repositório: https://github.com/sonochiwa/sa-aspect-ratio-fixes
- Commit efetivamente analisado: `de5d7178f0b66dc4973bd6d11f134a02dec7a2f2`
- Licença: MIT
- Arquivos: `src/world.cpp`; `src/addresses.h`; `LICENSE`.

SetFovHook/CalculateAspectRatioHook/ApplyFovFix separam FOV solicitado, FOV de desenho e enquadramento/raios da mira. Seus operandos de aspect em 0x5219DA são fora do bloco direto do mouse 0x52225D. O plugin não duplica esses patches.

## WidescreenFixesPack

- Repositório: https://github.com/ThirteenAG/WidescreenFixesPack
- Commit efetivamente analisado: `f10753bbc51b866fca36dc320ed5dd4829c56741`
- Licença: GPL-3.0, reference only, no implementation incorporated
- Arquivos: `source/GTASA.FusionFix/Draw.ixx`; `source/GTASA.FusionFix/Camera.ixx`; `source/GTASA.FusionFix/Pad.ixx`; `source/GTASA.FusionFix/HighFPS.ixx`; `license`.

Somente GTASA.FusionFix clássico foi usado: CDraw::ConvertFOV/SetFOV, base vs scaled FOV, CPad e HighFPS. FOV horizontal convertido via perspectiva; nenhuma compensação global aspect/4:3 inserida na sensibilidade. O clone completo falhou; arquivos clássicos foram obtidos no commit exato via raw/API. Nenhum módulo DE é fonte de endereços.

## SAMP-Sensfix

- Repositório: https://github.com/Montrii/SAMP-Sensfix
- Commit efetivamente analisado: `1ef9bd2a46b6bc6af27c135675f97f77c1b9867e`
- Licença: MIT
- Arquivos: `Sensfix/sensfix.lua`; `LICENSE`.

SetSens/detectSens implementam preferências por arma com escritas H/V globais. Útil para expectativas de jogadores; não determina o ganho angular efetivo. Nenhum Lua/binary incorporado.

## Sensitivity-Fix-Set

- Repositório: https://github.com/Vahinkolaukausosuma/GTA-SA-Sensitivity-Fix-Set
- Commit efetivamente analisado: `00fead3d8447465c3d43267dce35e2028a94b43a`
- Licença: No explicit root license found; reference only
- Arquivos: `Gtasa_sensfix/main.cpp`.

ReadInt/WriteFloat e fluxo de menu confirmam endereços de referência e ajustes separados. Nenhum código incorporado; pesquisa não é substituição de fórmula por rotina.

## sa-high-polling-rate-fix

- Repositório: https://github.com/sonochiwa/sa-high-polling-rate-fix
- Commit efetivamente analisado: `9daf019bce179c82b39208af2da0ed8e9458e1dd`
- Licença: MIT
- Arquivos: `src/raw_input.cpp`; `src/mouse_device.cpp`; `LICENSE`.

Base original v1.0.7 preservada no ZIP baseline, com MIT/créditos. Acumuladores independentes por consumidor e entrega DirectInput estudados. Não se substituiu a infraestrutura existente de proxies/hooks.

## SDL

- Repositório: https://github.com/libsdl-org/SDL
- Commit efetivamente analisado: `854b072e25cec8d58a3ff772e8792d74049da172`
- Licença: zlib
- Arquivos: `src/video/windows/SDL_windowsevents.c`; `LICENSE.txt`.

WIN_PollRawInput em SDL_windowsevents.c usa GetRawInputBuffer, armazenamento reutilizado e offset WOW64 +8. A 0.8 mantém seu decoder próprio de duas passagens e crescimento limitado 4–64 KiB, sem adicionar SDL ao plugin.

## DirectXTK

- Repositório: https://github.com/microsoft/DirectXTK
- Commit efetivamente analisado: `e6612353f64301c4f358ef8af0c39b58de40fe49`
- Licença: MIT
- Arquivos: `Src/Mouse.cpp`; `LICENSE`.

Mouse::ProcessMessage WM_INPUT trata movimento relativo como deslocamento acumulado; foco e absoluto têm estados próprios. Referência arquitetural para preservar separação de foco/acumulação; nenhuma dependência adicionada.

## win32

- Repositório: https://github.com/MicrosoftDocs/win32
- Commit efetivamente analisado: `bc82a65f74ef2c4f2f44a3d7db5f7cfebfdc3583`
- Licença: CC-BY-4.0 documentation; MIT code samples
- Arquivos: `desktop-src/inputdev/using-raw-input.md`; `desktop-src/inputdev/about-raw-input.md`; `desktop-src/SysInfo/acquiring-high-resolution-time-stamps.md`; `LICENSE`; `LICENSE-CODE`.

Using Raw Input e About Raw Input: WM_INPUT removido é tratado com GetRawInputData antes de drenar os demais. QPC mede intervalos de software; não é timestamp do sensor ou prova de mouse-to-photon.

## sdk-api

- Repositório: https://github.com/MicrosoftDocs/sdk-api
- Commit efetivamente analisado: `656e9656bfaef34dd29cd7ee9e1146aec17e924c`
- Licença: CC-BY-4.0 documentation; MIT code samples
- Arquivos: `sdk-api-src/content/winuser/nf-winuser-getrawinputbuffer.md`; `sdk-api-src/content/winuser/nf-winuser-getrawinputdata.md`; `sdk-api-src/content/winuser/nf-winuser-registerrawinputdevices.md`; `sdk-api-src/content/winuser/nf-winuser-defrawinputproc.md`; `LICENSE`; `LICENSE-CODE`.

GetRawInputBuffer remove as mensagens correspondentes e devolve quantidade de estruturas; pcbSize é capacidade/consulta, não garantia de bytes válidos emitidos. Documenta WOW64 (*pcbSize*8 e alinhamento de 8). RegisterRawInputDevices tem ownership de processo; DefRawInputProc não é uma segunda recuperação de dados já consumidos.

## minhook

- Repositório: https://github.com/TsudaKageyu/minhook
- Commit efetivamente analisado: `1e2fe868bfae031db0013b4a51b73bd294ec23d6`
- Licença: BSD-2-Clause; existing vendored dependency retained
- Arquivos: `src/hook.c`; `src/trampoline.c`; `src/hde/hde32.c`; `LICENSE.txt`.

Freeze/Unfreeze/ProcessThreadIPs e criação/relocação de trampolines foram revisados como referência. O vendor fornecido permanece o mesmo. Não se trocou de biblioteca nem se adicionou mid-hook de câmera para diagnóstico.

## Ultimate-ASI-Loader

- Repositório: https://github.com/ThirteenAG/Ultimate-ASI-Loader
- Commit efetivamente analisado: `3444a8a9be09f1d7da2a215e5619849007bac18c`
- Licença: MIT
- Arquivos: `source/loader/main.cpp`; `source/loader/plugins/plugins.cpp`; `source/loader/core/loader.cpp`; `source/loader/proxy/proxy.cpp`; `license`.

DllMain/startup/plugins::CallInitializeASI demonstram opções de carregamento sob/fora de loader lock e inicialização única. Bootstrap do projeto foi preservado: thread CRT, pinning, hooks e lifetime de processo. Não se promete unload arbitrário.

## gtasa-pc-matching

- Repositório: https://github.com/almamu/gtasa-pc-matching
- Commit efetivamente analisado: `cdec6908f3a8620b97c07ecc60698e904de8c737`
- Licença: GPL-3.0, reference only, no implementation incorporated
- Arquivos: `src/Game/Core/Camera.cpp`; `src/Game/Core/Pad.cpp`; `config/labels/Game/Core/Camera.csv`; `config/aliases/Game/Core/Camera.csv`; `config/labels/Game/Animation/AnimBlendHierarchy.csv`; `config/functions.csv`; `LICENSE`.

Reconstrução PC complementar de Camera.cpp/Pad.cpp, dispatch 0x526FC0, três rotinas prioritárias, câmera padrão FollowPed_SA e FollowCar_SA. Confere −2,5/+4 no aim/follow legado, −3/+3 no M16; zoom, gates e filtros são caminhos distintos. A origem fonte GPL não foi importada; relações matemáticas e contratos locais foram implementados independentemente.

## gtasa-pc-matching historical disassembly

- Repositório: https://github.com/Almamu/gtasa-pc-matching
- Commit efetivamente analisado: `86abee59e75033dc1fcc2749d833b78f7c81f6c6`
- Licença: GPL-3.0, factual interoperability reference only
- Arquivos: `asm/text/0050eb70_ZN4CCam25Process_1rstPersonPedOnPCERK7CVectorfff.asm`; `asm/text/0050f970_ZN4CCam26Process_FollowPedWithMouseERK7CVectorfff.asm`; `asm/text/005105c0_ZN4CCam21Process_M16_1stPersonERK7CVectorfff.asm`; `asm/text/00511b50_ZN4CCam14Process_RocketERK7CVectorfffb.asm`; `asm/text/00521500_ZN4CCam17Process_AimWeaponERK7CVectorfff.asm`; `asm/text/00526fc0_ZN4CCam7ProcessEv.asm`.

Desassemblagem anterior à substituição dos seis arquivos por C++. Confere a ordem V→H do AimWeapon, a ordem exata x87/spills/reloads, joins, calls/gates do M16, coeficientes em 0x859024/0x858B90/0x8631B0/0x858B3C e FOV/80 em 0x85A5C4. Esses fatos fundamentam os contratos; não há função de jogo copiada ou distribuída.

## Contratos oficiais e relação com implementação

- https://learn.microsoft.com/en-us/windows/win32/inputdev/using-raw-input
- https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getrawinputbuffer
- https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getrawinputdata
- https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerrawinputdevices
- https://learn.microsoft.com/en-us/windows/win32/sysinfo/acquiring-high-resolution-time-stamps

A autoridade sobre APIs é Microsoft, não o comportamento dos doubles ou de outra biblioteca. A revisão manteve a leitura individual do WM_INPUT retirado da fila, o decoder bounded x86/WOW64, acumuladores independentes e perda explícita de lote malformado já consumido. Um erro não permite recuperar magicamente mensagens que saíram da fila.

A fórmula reconstruída e os pontos de aplicação estão em CAMERA_ENGINE.md. Frame independence refere-se ao deslocamento direto por counts com contexto constante; aspect independence não confunde FOV base/renderizado nem pixels com ângulos. Não foram inventados patches temporais, fatores globais de aspect ou INIs sem mecanismo.

## Ferramentas de validação adicionais

QEMU i386 10.0.13 é uma ferramenta externa de teste (GPL), não uma dependência nem componente distribuído do ASI. O host rejeitou ELF32 nativo; o runner registra explicitamente emulação e executa 1000 casos com operandos/targets planejados pelo código de produção. GCC/MinGW, CMake, binutils e sanitizers são ferramentas de build/teste, não código adicionado ao plugin. Os runtimes estáticos e dependências existentes continuam sujeitos aos avisos já incluídos. Não se anuncia validação nativa Windows por essas ferramentas.
