# Revisão independente — Feature Completion

Revisor independente com contexto novo, leitura do plano/contratos e diff desde `371d4e9`; não alterou checkout nem delegou outra auditoria. Veredito inicial: **With fixes**. Experimentos isolados reproduziram dois P1 e um P2; também identificaram uma lacuna de qualificação nativa P2. Não houve segundo ciclo de auditoria.

| Achado | Reprodução | Resolução |
|---|---|---|
| P1 registro alterado durante preparação | GetForegroundWindow instala HWND77/INPUTSINK depois da primeira consulta; ativação sobrescreve terceiro. | Nova regressão foreign_during_prepare falhou antes; consulta final compara presença, página e tuple exatos antes da escrita. Passou depois. |
| P1 entrada aceita para instalar mas rejeitada para retirar | PUSH imm32;RET antes de Configure/Update instala um operando e depois impede sua retirada. | detour_before_install/update falharam antes; mesma prova decodificada de entrada em AnalyzeCameraOperands e retirada. Passaram depois. |
| P2 Raw desabilitado deixa Pending | Raw=false/Sensitivity=true, sem hook que atualize o estado. | raw_disabled e caso host numérico falharam; estado efetivo exige Raw sem modificar o pedido INI. Passaram depois. |
| P2 smoke ASI só positivo | Não comprovava yield/HRESULT nem perda de worker/foreign/native-format. | Sete filhos isolados agora incluem foreign-owner com SafeFallback=0, capture-stop e layout custom válido para DirectInput e incompatível com Raw. Ver CI; não foi executado em Linux. |

Após correções, suite integrada local: 21 testes CTest passaram; x87 foi skip explícito. Câmera 15 casos, Raw 22 e diagnósticos 58 passaram com ASan/UBSan; três harnesses passaram com TSan. Fontes correspondem a `a005d80`. Os logs RED→GREEN e seus hashes constam de local-validation.json.

## Questões consideradas e decisões

- Hardware/jogo/mods: exigem qualificação externa e permanecem NOT RUN, sem promoção a PRODUCTION VALIDATED.
- CI, benchmark e pacote: estavam pendentes na revisão e são gates da entrega, não exclusões do escopo. As execuções SDK isoladas não os substituem.
- Query/write Raw e writer estrangeiro não cooperante: Win32 não fornece CAS nem distingue outro registrant que publique tuple idêntica. A correção minimiza a janela, detecta mudanças observáveis e documenta o limite; não promete atomicidade impossível. Custo residual: interferência no intervalo final entre APIs.
- Módulos inalterados não foram reauditados recursivamente. As quatro revisões arquiteturais e o inventário inicial permanecem preservados; a revisão final priorizou o diff implementado.

AGENTS.md, skills, dependências, licenças e baseline foram comparados ao commit base sem diferenças. Não há merge ou release pública autorizado por esta revisão.

## Revisão SDK e transições finais

Uma revisão independente limitada às correções nativas posteriores encontrou a mudança visível de DEVNOTIFY indevidamente mascarada e a classificação do teste buffered sem estímulo. Regressões foreign_notify_takeover e native_pipeline_policy reproduziram ambos antes da correção. O resultado inicial consultado é preservado exatamente, com tolerância apenas na confirmação da solicitação. A revisão dirigida de RawWindowLease/RecoverRawLoss/WrapMouseDevice/capacidade não encontrou bloqueadores; capture_loss_camera, slots_camera e raw_failure_camera passaram. Windows final ainda é gate, não inferido desses testes host.

## Último delta de ownership Raw

A reprodução `foreign_after_unconfirmed_write` mostrou que uma consulta pós-escrita conflitante deixava uma reivindicação pendente reutilizável pelo cleanup. A correção em `04e588a` a invalida antes da limpeza. O revisor independente confirmou RED no binário anterior, GREEN no normal e ASan/UBSan, além dos controles `idle_removal_failure` e `page_registration`, sem bloqueadores nesse delta. Não houve alteração de épocas, ABI ou da política de retry após query error transitório. Os 25 casos Raw passaram nas duas configurações locais.
