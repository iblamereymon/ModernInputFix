# Lifecycle 0.11.0-dev — Feature Completion

Instalação, revalidação e retirada compartilham uma prova decodificada da entrada, incluindo rejeição de PUSH/RET e trampolines imediatos. Retirada prova novamente fronteiras desde a entrada sob pausa coordenada; bytes estrangeiros embutindo o antigo DWORD não são sobrescritos. Rollback incompleto mantém incerteza por palavra/cache/proteção até prova positiva, mesmo sem DWORD exatamente igual à célula instalada. Irmãos verificáveis são tratados independentemente.

Handover nativo é irreversível até reinício. Um timer de câmera, criado somente para retirada transitória pendente, tenta uma passagem por wake com backoff até 500 ms, sem depender de chamadas posteriores do proxy. Se um site perde a validação enquanto Raw continua ativo, esse mesmo timer retira somente os operandos ainda próprios do site rejeitado. Os sites saudáveis continuam ativos. Se as referências globais falham, a retirada abrange todos os sites; a recuperação de leitura não reinstala correções. Ambiguidade permanente e proteção sem evidência permanecem Degraded com células process-pinned; não há hot unload. Caminhos desconhecidos não ganham hooks especulativos. Cobertura de cinco sites, perfis conservador/testing e qualificação in-game permanecem distintos. Consulte AUDIT_REPORT.md, FEATURE_COMPLETION_MATRIX.md e o manual de testes; resultados nativos devem corresponder ao commit do pacote.

# Lifecycle 0.10.0-dev (histórico)

Um certificado exato de bytes/dependências evita HDE repetido, mantendo leitura nova do código e de cada coeficiente por atualização. Alterações/falhas invalidam a reutilização; fallback escalar ou observação incompleta não é certificado. A revalidação dos cinco sites ocorre antes do cache de referências: ownership/opcode e fluxo/coeficientes devem continuar válidos. Falha local retira somente o site afetado. Restauração escreve apenas operandos com opcode e valor instalado próprios; instrução estrangeira desconhecida fica intacta, com células residuais vivas/CameraDegraded. CameraConflict significa retirada limpa sob conflito; não é cobertura ativa. Não há reativação automática. Falha de proteção permanece conservadoramente degradada. O laboratório Windows testa APIs de produção e fixtures independentes, não dispatch da câmera no GTA. Consulte docs/REPORT_0_10_0.md e docs/MANUAL_SAMP_0_10_0.md. As seções abaixo registram os modelos e histórico, não aprovação dentro do jogo.

# Camera Engine — 0.9.0-dev

Targets são validados após o ganho por rotina e a conversão float. Saídas são preservadas em falhas, subnormais representáveis são aceitos e underflow positivo para zero é rejeitado. Refresh valida todos os pontos ativos antes de publicar células e atualizar referências. Stores H/V separados continuam exigindo qualificação da sincronização com leitores reais do jogo.

Os cinco pontos, coeficientes e contratos locais descritos abaixo foram preservados. A câmera continua experimental. O mapa atualizado está em docs/CAMERA_PATHS_0_9_0.md e as evidências em docs/REPORT_0_9_0.md.

## Contratos herdados da 0.8.0-dev

# Camera Engine — ModernInputFix 0.8.0-dev

## Escopo e evidência

Continuação do código 0.7.0, GTA SA 1.0 US fixo, sem identificação por versão/hash do executável. Os cinco pontos conhecidos agora possuem modelos próprios e contratos locais de instruções. São implementações funcionais **experimentais**: existem redirecionamentos de operandos em produção, não apenas cálculos de teste. A ativação e a estabilidade no GTA/Windows continuam sem validação real.

GTA-Reversed confirma dois modelos, mas deixa AimWeapon/FollowPedWithMouse/M16 como stubs. A reconstrução adicional usa a desassemblagem PC do projeto público `Almamu/gtasa-pc-matching` em `86abee59e75033dc1fcc2749d833b78f7c81f6c6`, conferida com seu C++ posteriormente correspondente em `cdec6908f3a8620b97c07ecc60698e904de8c737`. Não se importou sua implementação GPL. Endereços, instruções e relações de dados foram usados como fatos de interoperabilidade para guardas e código original. Os commits/arquivos/hashes estão em `validation/0.8.0/references.json`.

## Modelo integrado

Sejam H/V as referências originais em 0xB6EC1C/0xB6EC18; F o `CCam.FOV` solicitado, em graus; Mx/My os movimentos float do estado do mouse, depois da inversão que o próprio CPad aplica. O fator comum é q=F/80. Antes dos limites e das contribuições automáticas:

```
DeltaYaw   = -Cx * Mx * q * H
DeltaPitch = +Cy * My * q * V

TargetX = H * SensitivityX
TargetY = H * (Cx/Cy) * (LinkAxes ? SensitivityX : SensitivityY)
```

A segunda fórmula aplica-se quando `FixAxisImbalance=1` e o contrato angular está reconhecido. Assim, Cy*TargetY=Cx*H*multY. `LinkAxes=1` iguala magnitudes angulares para counts equivalentes, antes de clipping. O sinal de cada eixo e a inversão permanecem no fluxo original. Com correção desligada preserva-se V, ou H quando o operando já foi redirecionado externamente para H. O alvo anterior nunca vira referência do próximo frame.

O plugin preserva a referência horizontal, o FOV/zoom e as diferenças intencionais de ganho entre rotinas. Não iguala arbitrariamente os coeficientes horizontais de todos os modos. A opção atua no escalar da câmera, sem arredondar ou modificar counts de Raw Input/UI.

## Matriz dos cinco pontos

Fórmulas originais indicam somente o caminho direto do mouse. Os ganhos são por count e incluem q. Em todas as linhas: testes do cálculo de produção, planner HDE32, contrato ordenado, transações, mutações e execução emulada dos fragmentos; Windows/GTA/SA-MP/open.mp **não executados**.

| Rotina / entrada | Caminho mouse e fórmula original (yaw; pitch) | Ganho X; Y | Desproporção e correção | Operandos H; V redirecionados | Estado |
|---|---|---|---|---|---|
| Process_1rstPersonPedOnPC / 0x50EB70 | Movimento não zero; −3 Mx q H; +4 My q V | 3qH; 4qV | Referências distintas e 3:4; TargetY=0,75H*multY | 0x50F03C; 0x50F048 | Angular experimental + mouse naturalmente independente de tempo/aspect no contexto equivalente |
| Process_FollowPedWithMouse / 0x50F970 | Movimento não zero, controles permitidos; −2,5 Mx q H; +4 My q V | 2,5qH; 4qV | Referências distintas e 2,5:4; TargetY=0,625H*multY | 0x50FB18; 0x50FB28 | Nova normalização experimental |
| Process_M16_1stPerson / 0x5105C0 | Movimento não zero e gates de input válidos; −3 Mx q H; +3 My q V | 3qH; 3qV | Coeficientes já iguais; TargetY=H*multY, fator 1 | 0x510C1C; 0x510C28 | Referência X/Y normalizada; nenhum fator 3/4 |
| Process_Rocket / 0x511B50 | Movimento não zero; −3 Mx q H; +4 My q V | 3qH; 4qV | Referências distintas e 3:4; TargetY=0,75H*multY | 0x511DFE; 0x511E0A | Normalização anterior mantida, guarda reforçada |
| Process_AimWeapon / 0x521500 | Sem alvo lock-on, mouse3rd habilitado, controles permitidos e movimento; −2,5 Mx q H; +4 My q V | 2,5qH; 4qV | Referências distintas e 2,5:4; TargetY=0,625H*multY | 0x5222A0; 0x52228E | Nova normalização experimental P0 |

No AimWeapon, **H vem depois de V**. A 0.7 só procurava H antes de V; por isso o ponto era rejeitado apesar de constar na tabela. O planner 0.8 aceita o único H num raio limitado em ambos os sentidos, rejeita candidatos ambíguos e usa o contrato próprio para certificar a relação matemática.

## AimWeapon, combate e transições

A seleção `CCam::Process` em 0x526FC0 encaminha AIMWEAPON, AIMWEAPON_FROMCAR e AIMWEAPON_ATTACHED à rotina 0x521500. Dentro dela, lock-on tem um ramo próprio; gamepad tem sticks quadráticos, timestep e suavização exponencial; o mouse tem o bloco direto descrito acima e zera AlphaSpeed/BetaSpeed, sem passar pelo filtro do stick. Só os dois operandos de sensibilidade desse último bloco são alterados.

O FOV desejado normalmente é 70°, AK47/M4 usam 50° e country rifle usa 35°. A aproximação do FOV usa tempo para manter a velocidade de zoom; isso não é multiplicação indevida dos counts. O plugin preserva essa operação. Os limites de pitch dependem de AIMWEAPON_SETTINGS: a linha a pé usa aproximadamente +45°/−89°, bike/carro +35°/−70°, com limites próprios para melee. Nenhuma tabela de combate foi modificada.

Os ângulos de enquadramento da mira usam tan(FOV/2), crosshair e aspect antes/fora da resposta direta do mouse. Eles posicionam a câmera/raio de mira; não representam ganho angular por count. Não foram tratados como erro de sensibilidade. Recoil, bump, dispersão, hitboxes, cadência, animações, posição da mira e lock-on permanecem no código original. Transições ainda podem misturar câmeras com FOVs/limites diferentes; não se atribui a rotação automática ao mouse.

## FollowPedWithMouse e a câmera livre padrão

Na rotina antiga 0x50F970, os counts viram produtos −2,5/+4, depois q e H/V. O caminho de gamepad é separado e usa timestep. Fades, câmera forçada atrás/frente, trem, colisão, limites de pitch e retorno da distância são operações distintas; a correção não as remove.

**A câmera livre padrão normalmente usa Process_FollowPed_SA (0x522D40), não necessariamente Process_FollowPedWithMouse.** O dispatch contém USE_FOLLOWPED_SA_WITH_MOUSE=true. Sua contribuição direta do mouse já usa −2,5 Mx q H e +2,5 My q H: está angularmente equilibrada. Os cálculos temporais de seguimento não justificam multiplicar/dividir esses counts por FPS. Não se adicionou patch nessa rotina já equilibrada. Consequência explícita: os multiplicadores personalizados desta versão cobrem os cinco pontos da tabela, não todos os modos não redirecionados.

## M16, sniper, primeira pessoa e veículos

M16 é compartilhada por SNIPER, M16_1STPERSON, HELICANNON_1STPERSON e CAMERA. O mouse usa −3/+3; o gate de controles desabilitados, saída do frontend e timestep não positivo zera a entrada quando apropriado. Sticks, suavização, zoom e soft limits de entidades anexadas são separados. O patch não remove gates nem fatores temporais de zoom/bump. Sniper limita FOV a 15–70°; câmera fotográfica permite 3–70°. Esses limites e seus filtros permanecem originais.

Os modos RUNABOUT listados no dispatch entram em Process_1rstPersonPedOnPC, inclusive SNIPER_RUNABOUT, que conserva FOV variável. Isso não prova que todos os modos selecionáveis por mods têm o mesmo dispatch.

Process_FollowCar_SA (0x5245B0), incluindo estados de moto, possui contribuição direta −2 Mx q H/+2 My q H quando mouse look é permitido. Os sticks, o timer de retorno, steering/flying, colisão, limites por veículo e câmeras automáticas são diferentes. O caminho direto já é equilibrado e não recebeu patch. Process_1stPerson de veículos (0x517EA0) reconstrói orientação de matrizes do veículo; não é o mesmo modelo de mouse. WheelCam, cinematográficas, editor, scripts e câmeras acrescentadas por mods não possuem normalização prometida nesta versão.

## Independência temporal e projeção

Nos cinco blocos da tabela, tempo e aspect não aparecem na transformação direta dos counts. Para H, F e contexto constantes, somar cada pacote ou somar por frame produz a mesma soma angular, salvo arredondamento float. A conservação do plugin foi testada separadamente com produtor/consumidores reais do harness, frames vazios, rajadas, 30→144, 144→30, 60→240, 240→60 FPS, oscilações 25–500 FPS e picos de 180 ms. M16 mantém seu gate de pausa; esta propriedade não implica resposta durante pausa/controles desabilitados.

O FOV usado nesses blocos é `CCam.FOV` (+0xB4), não o FOV convertido para renderização. No renderer clássico e nas referências widescreen, horizontal/vertical relacionam-se por `hFOV=2*atan(tan(vFOV/2)*aspect)`. A conversão de projeção muda pixels por ângulo. Não é automaticamente um multiplicador de sensibilidade. FusionFix separa base e scaled FOV; AspectRatioFixes também trata os offsets de mira e o draw FOV. O ModernInputFix não redireciona novamente esses cálculos.

Por isso não há módulos temporais/de projeção artificiais nem opções INI FrameIndependentSensitivity/AspectRatioFix. A classificação é **mouse naturalmente invariante em contexto equivalente**, não "novo patch de FPS/aspect". Mudanças reais de FOV, transições, limites, movimento automático e modificações externas não são contextos equivalentes. A validação visual em todas as resoluções continua pendente.

## Guardas, arquitetura e ownership

- `camera_flow_contract.h`: registro dos cinco pontos, caminhos e contratos ordenados. Confere usos exatos dos coeficientes (−3/+4, −2,5/+4 ou −3/+3), FOV/80, pilha x87, spill/reload, referências H/V e os outputs/joins. M16 também confere o bloco dos coeficientes e seus gates/calls/jumps locais.
- `camera_operand_plan.h`: HDE32 existente decodifica de entrada conhecida, com scratch limitado; valida fronteiras, operandos, candidato H único, detours comuns, instruções truncadas/embutidas. Constantes soltas não certificam mais normalização.
- `camera_sensitivity.h`: único cálculo de ganho por rotina e multiplicadores, sem multiplicações cumulativas.
- `sensitivity_fix.cpp`: referências adjacentes amostradas em uma leitura, células float alinhadas com lifetime do processo, transações separadas e revalidação do contrato com threads pausadas imediatamente antes da escrita.
- `patch_transaction.h`/`thread_freeze.cpp`: mecanismo existente preservado; revalida opcode e operando, VirtualProtect, escrita, flush, rollback e restauração de proteção. No restore, remove apenas operandos ainda próprios; código externo não é sobrescrito. Falha de câmera não desliga Raw Input.

São guardas **locais**, não execução simbólica da função inteira. Uma alteração externa anterior ao bloco que mantenha suas instruções mas mude o estado de entrada pode escapar. Fronteiras locais não certificam toda a segurança do congelamento de threads no Windows. O mutex de coordenação não impede um plugin terceiro não cooperativo de escrever simultaneamente. Essas limitações exigem qualificação nativa.

H/V de terceiros já igualados são reconhecidos; não se usa o alvo escalado anterior como entrada. Se o contrato matemático falhar mas os operandos permanecerem conhecidos, a rotina fica ScalarOnly, sem fator angular especulativo. Detours/operandos desconhecidos recusam o ponto. A suspensão no Native Fallback restaura ownership e mantém sensibilidade suspensa até reinício; não foi adicionada reinstalação periódica sem prova de segurança.

O menu e a câmera normalmente executam no mesmo thread do jogo; a atualização acontece sincronicamente na entrega DirectInput. Uma leitura contígua reduz chamadas e atualizações redundantes. Ela não promete snapshot atômico de dois floats contra escritores externos arbitrários, nem publicação simultânea de todas as câmeras sob threads externas.

## Estados e diagnóstico

`CurrentCameraCoverage(row)` publica flags atômicas: ScalarOnly=1, AngularNormalized=2, TemporalNative=4, ProjectionNative=8, ExternalScalar=16, Conflict=32, Suspended=64, Experimental=128, Degraded=256. As linhas são 0 primeiro-personagem, 1 follow legado, 2 M16, 3 rocket, 4 aim. O writer opcional enumera cada linha, evitando perder estados intermediários na agregação de um único evento.

Os estados representam o último planejamento/commit/suspensão observado. Não há varredura contínua de código externo depois da instalação; um mod que reescreva instruções ou operandos posteriormente pode tornar esse snapshot desatualizado. A cobertura não é monitor de integridade em tempo real.

O evento CameraPathActive mantém row nos 16 bits altos e path nos baixos: 0 scalar, 1 primeiro-personagem, 2 rocket, 3 follow, 4 M16, 5 aim. Os flags Native descrevem a fórmula direta reconhecida, nunca validação nativa executada.

O trace opcional ganhou sequência limitada ao buffer, mas continua explicitamente `phase=directinput_delivery`. Não é um par before/after da atualização da câmera. Um hook adicional de câmera apenas para diagnóstico exigiria novo ownership/trampoline/compatibilidade; não foi introduzido sem uma fronteira nativa segura. Não se calcula YawGain/PitchGain desse trace como se comprovasse a rotação causada pelo pacote. Para medir ganho real, siga NATIVE_VALIDATION.md.

## Verificação e limites de aceitação

Foram exercitados os mecanismos de produção, não só uma fórmula independente: cálculo de alvos, HDE32, contratos, transações de patch e captura/consumo. As fixtures são fragmentos x86 montados independentemente, não bytes extraídos de um GTA em execução. Execução QEMU valida as instruções x87 com os operandos planejados, mas não o ABI Windows nem as funções completas. Há 355 mutações do bloco principal e 245 cenários de integração variável; a matriz matemática de cinco rotinas contém 1.650 combinações FOV/FPS/aspect. Outros testes preservam os cenários anteriores de aquisição, falhas, buffers e concorrência.

A cobertura dos três pontos prioritários foi ampliada com implementação efetiva. Não se declara SensFix universal, estabilidade nativa, ganho real no GTA, preservação de todas as transições de mods ou suporte a qualquer câmera externa. Esses gates permanecem no procedimento de validação nativa.
