# P1 — segurança da inicialização

A P1 foi implementada em código e revalidada nos testes locais disponíveis. **Ainda não está
homologada no Windows/GTA e não há ASI pronto para instalação neste pacote.** O ambiente temporário
reiniciou durante o trabalho; restaurei a Fase 0 salva, reconstruí a P1 e gerei novas evidências.

## Mudanças e causas

- Startup com estados explícitos, nova tentativa após falha inicial e uma geração compartilhada entre
  chamadas concorrentes. A antiga flag podia bloquear novas tentativas permanentemente.
- Hooks condicionados à posse do mutex original, retornos verificados e trampoline publicado antes da ativação.
- Trampoline e referência do dinput8 mantidos após falha de ativação. O MinHook pode já ter redirecionado
  threads para esse código; liberá-lo imediatamente criaria risco de memória inválida.
- Limpeza de janela/classe/timer/registro Raw Input, respeitando um novo proprietário do registro.
  Falha de limpeza ou encerramento depois de Ready bloqueia reinício automático sem recuperação dos consumidores.
- Threads criadas pelo mecanismo do CRT; notificações necessárias ao CRT estático preservadas.
- INI básico efetivo e log agregado opcional, sem parsing ou gravação em disco na captura/consumo.

## Verificações e resultados

A06, o teste da inicialização sem nova tentativa, passou. A suíte P1 executa 17 cenários, com
verificações de configuração, hooks, concorrência, falhas de API, bootstrap e diagnóstico. Também
verifiquei que os testes rejeitam três regressões introduzidas apenas em cópias para teste.

A conservação dos movimentos continuou passando em 952.500 relatórios sintéticos com oito consumidores
sequenciais. Seis testes originais continuam vermelhos: coerência X/Y, reset de botões, slots reutilizados,
overflow, notificações compartilhadas e botão preso após perder foco. Eles não foram corrigidos nesta etapa.

Os testes usam o código atual, substitutos explícitos das fronteiras Windows/MinHook/CRT/COM e threads
reais do host quando necessário. Isso não comprova funcionamento real no Windows, DirectInput ou GTA.
AddressSanitizer/UndefinedBehaviorSanitizer foram reexecutados. LeakSanitizer falha sob ptrace neste
ambiente e ficou explicitamente desativado na execução final; não foi declarada ausência de vazamentos.

## Arquivos, riscos e limites

P1_REPORT.md lista causas, estratégia, arquivos modificados, justificativas, testes, resultados,
riscos e limitações. P1_VALIDATION_WINDOWS.md contém o próximo gate. O fonte original, hashes,
licença e referência Git continuam preservados. MinHook, mouse_device, legacy_messages e clock
não foram modificados. Os algoritmos de movimento/botões/scroll permanecem os originais.

O INI suporta somente General.SchemaVersion/Enabled, RawInput.Enabled e Debug.Enabled/LogErrors.
O log é local, limitado a 1 MiB e agregado por uma thread separada quando habilitado. Não registra
conteúdo digitado ou relatórios individuais do mouse. Não há telemetria.

Faltam compilação Release/Debug Win32, análise estática nativa, teste real de startup Windows, carregamento
por ASI loaders, testes no GTA/SA-MP/open.mp, overlays, heaps/handles e hardware. A CI está preparada,
mas não foi executada. SensFix, DPI Awareness, câmera, GetRawInputBuffer e hot plug não foram implementados.
A P2 não foi iniciada. Nenhum ganho de FPS, CPU ou latência foi anunciado.

Antes de instalar uma futura versão compilada, remova todas as cópias do HighPollingRateFix original.
O projeto ainda mantém o nome/metadados originais do binário de desenvolvimento até a etapa de renomeação.
