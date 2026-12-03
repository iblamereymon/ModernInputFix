# Integração da baseline 0.8.0-dev

## Origem e preservação

A integração parte de main em dc69da2f30b141340153e0aa7f74eee67ca26758 e usa o ZIP ModernInputFix-0.8.0-dev-Release-x86.zip fornecido pelo responsável. SHA-256 b5eaf577a0ff01bbeccd38e83e91d7da4b9c4d8f9d82f51ff62807c248776e78. Os 1.118 arquivos relacionados no SHA256SUMS original foram conferidos, com zero divergências.

Foram importados 1.089 arquivos e excluídos 30 outputs gerados, registrados individualmente em IMPORT_0_8_0.json. O fixture baseline/upstream-v1.0.7.zip foi mantido para o verificador e o build de referência existente. Fontes históricas são fixtures de comparação. O desenvolvimento usa exclusivamente src/ da 0.8.0-dev.

AGENTS.md e os 80 arquivos das 15 skills permanecem idênticos ao commit de configuração. A proveniência e SHA256SUMS históricos descrevem o pacote original, incluindo seus ASIs excluídos do Git. Cada novo pacote MSVC recebe manifesto e proveniência próprios.

A revisão encontrou normalização CRLF em 37 blobs históricos. Foram ajustados os atributos da raiz e de três fixtures upstream aninhados para preservar os bytes de código e relatórios. As mudanças de atributos são infraestrutura, explicitamente separadas dos dados importados.

## Arquitetura e estado funcional

O bootstrap usa inicialização diferida, runtime e hooks MinHook, com proxy COM DirectInput. A captura Raw Input alimenta acumuladores independentes por consumidor, estado agregado dos dispositivos e latch de botões. Foco, hotplug, clipping, DPI e fallback têm módulos próprios. O lote inválido consumido registra perda potencial e solicita fallback sem repetir prefixos.

A câmera usa HDE32, contratos locais do fluxo x87, células estáveis e transações de patches por rotina. Há cinco pontos de sensibilidade. A normalização angular continua experimental. O caminho direto do mouse é classificado como naturalmente invariante em contexto equivalente de tempo/projeção. Multiplicadores personalizados abrangem os cinco pontos redirecionados. A câmera padrão/veículos e diagnóstico pós-câmera universal permanecem fora dessa cobertura.

O fallback restaura patches próprios e mantém sensibilidade suspensa até reinício. Não foi adicionada identificação restritiva por hash/versão do GTA. Compatibilidade arbitrária com mods, ativação real dos pontos e segurança de handover sob carga precisam de qualificação no jogo.

## Infraestrutura

O workflow único .github/workflows/ci.yml mantém os jobs source-tests, windows e mingw-release. Windows usa windows-2022 e MSVC Win32 nas configurações Debug e Release. Mantém build MSBuild, análise do código, build CMake e verificação PE. CTest registra e executa os três smokes reais Windows de startup, entrada e DirectInput; os doubles continuam explicitamente classificados como testes de host.

O pacote usa cmake --install, os INIs, licenças e documentação. Verifica PE32/i386, versão 0.8.0.0, ASLR e DEP pelo verificador existente. Registra commit/run/configuração, hashes de todos os membros e hash externo do ZIP. O CI extrai o ZIP e reconfere seus membros antes do upload.

## Diagnósticos e revisão

A primeira tentativa MSVC detectou o nome DIDFT_OPTIONAL ausente no SDK Microsoft. A regressão foi reproduzida removendo a constante extra do double, que anteriormente ocultava a diferença. A correção usa o mesmo bit 0x80000000 com nome local, sem mudar a aceitação dos formatos. A suíte de integridade passou após a correção. O MSVC também rejeitou C4389 na comparação das flags e C4324 no padding intencional do acumulador. O tipo esperado passou a DWORD e o aviso de padding foi suprimido exclusivamente no struct, com static_assert do alinhamento de 64 bytes. Os warnings globais continuam tratados como erros.

Uma revisão independente da branch confirmou a resolução da preservação dos arquivos históricos e a ausência de outras divergências inesperadas nos 1.083 arquivos preservados, considerando as seis mudanças de infraestrutura então existentes. As revisões subsequentes, até bd29ae2, também aprovaram as correções MSVC e dos harnesses, sem novos achados importantes ou críticos.

O header de teste process.h sombreava o CRT incluído pela biblioteca padrão MSVC. Foi renomeado para thread_crt_stub.h e selecionado exclusivamente por MIF_HOST_TESTING nos três callers, preservando process.h real no ASI e nos smokes nativos. O runner de mutações P1 passou a definir explicitamente MIF_HOST_TESTING. A compilação MSVC do bootstrap de teste também exigiu um nome de função comum, TestDllMain, para exercitar o corpo com os doubles de convenção simplificada. O entry point nativo permaneceu DllMain.

## Resultados da execução final

O CTest local Linux concluiu 13 suítes aprovadas, zero falhas e uma ignorada, x87_execution. A geração dos casos x87 passou, mas a execução ELF32 estava indisponível e QEMU não estava instalado. Esse resultado não comprova ABI Windows.

O código validado é bd29ae2443cf6a577f4fe3087af4274b73909424. Durante a interrupção da sessão, as execuções de push e Pull Request terminaram com sucesso em 2026-12-02. A retomada em 2026-12-03 conferiu os resultados por API, sem repetir os testes aprovados.

- Push aprovado em https://github.com/iblamereymon/ModernInputFix/actions/runs/46977607336.
- Pull Request aprovado em https://github.com/iblamereymon/ModernInputFix/actions/runs/46977620487.
- Os quatro jobs source-tests, windows (Debug), windows (Release) e mingw-release passaram em ambas as execuções.
- MSBuild com análise do código e CMake compilaram o ASI usando MSVC Win32 nas duas configurações.
- tools/verify_pe.py e os nove testes adversariais de tests/tooling/test_verify_pe.py passaram contra cada ASI CMake.
- CTest nativo executou startup, input e directinput com sucesso, três de três em cada configuração.
- Os quatro harnesses MSVC de fonte, P1, integridade e funcionalidades passaram. Suas fronteiras Win32 continuam sendo doubles, explicitamente distintos dos três smokes.
- O CI instalou os artefatos, gerou e extraiu os pacotes e reconferiu SHA-256 de cada membro antes do upload.

O commit posterior de encerramento altera somente este relatório e o estado do plano. Ele usa [skip ci] para respeitar a orientação de retomada de não repetir testes ainda válidos. A árvore de produção, os testes, o workflow e as dependências coincidem com o commit validado acima.

### Pacotes MSVC verificados

Os artefatos abaixo estavam disponíveis e não expirados na consulta de 2026-12-03. A página da execução contém os links de download.

| Configuração | Artefato GitHub | ID | ASI SHA-256 | ZIP SHA-256 |
|---|---|---|---|---|
| Debug | ModernInputFix-MSVC-Debug-x86 | 15658169459 | d3d5637a95bc965354abee439ec27cf50e08a67eb14bf24db4616395fe41b7c2 | e72e7f2d8238c9237a193287a562f643381e2ddbc5c80f8f039fbd369a8c877c |
| Release | ModernInputFix-MSVC-Release-x86 | 15655939727 | 16fe6237345963560859b3757ea3da4946110f8152561fcdc4fe9a86e334980a | c585fb93f1332a619bb8817bf8d6f042057c11adc14bd329cfe7ab6da7a61d4c |

Também foram publicados baseline-Debug-Win32, baseline-Release-Win32, synthetic-results e ModernInputFix-MinGW-Release-x86-development. Os artefatos baseline contêm os logs de compilação, resultados dos harnesses, JUnit e logs do CTest nativo. Cada distribuição MSVC contém o ASI, INIs, licenças, documentação, PE_REPORT.json, BUILD_PROVENANCE.json e SHA256SUMS, acompanhada de checksum externo do ZIP.

A rede do workspace bloqueou o download de artefatos no domínio Azure Blob usado pelo GitHub. A validação de conteúdo e dos hashes ocorreu no runner, comprovada pelas etapas aprovadas e anotações Verified native package. Não foi realizada uma segunda validação local dos ZIPs nativos.

Há aviso de depreciação do runtime Node.js 20 nas actions upload-artifact@v4 e setup-msbuild@v2. O GitHub executou essas actions usando Node.js 24 e os jobs passaram.

### Estado preservado e manutenção

O manifesto de importação, os relatórios históricos e a proveniência original continuam registrando o ZIP recebido. A prova de preservação foi conferida novamente sobre AGENTS.md, os 80 arquivos das 15 skills, dependências, INIs, créditos e licenças. Os binários gerados continuam fora do Git.

AGENTS.md foi preservado integralmente conforme o escopo aprovado. Sua frase inicial sobre o repositório conter README e licença precede esta importação. Este relatório e os arquivos efetivos fornecem o estado atual.

### Commits da execução

O histórico mantém plano, importação, infraestrutura, diagnósticos e correções separados. O commit documental de encerramento sucede a lista abaixo.

```text
f6ec609 docs: plan approved 0.8.0 integration and native validation
01fea16 chore: import supplied ModernInputFix 0.8.0-dev source baseline
96916c0 ci: add native CTest smokes and verified MSVC distribution packages
4593534 fix: preserve historical archive bytes and expose MSVC diagnostics
419672c fix: prevent nested fixture attributes from normalizing evidence
34145d9 fix: support Microsoft SDK optional DirectInput object flags
14f872c fix: preserve cache alignment and use matching DirectInput types on MSVC
42f5d8f ci: expose verified native checksums and smoke outcomes
7e5a6a2 docs: record integration provenance review and validation boundaries
41ef654 ci: allow current validation while obsolete runners finish cancellation
ccc9234 fix: isolate test thread stub from MSVC standard library CRT headers
213c4d0 fix: use isolated CRT test boundary in bootstrap harness
4298c3a ci: run native smokes before complementary source doubles
70044d9 fix: select host boundaries when compiling P1 regression mutations
1ab8051 test: report failing P1 program case and process exit code
2b8ef4b ci: prioritize structured P1 failure annotations
220e35f ci: extract actual compiler errors from source harness diagnostics
972cbe0 ci: distinguish compiler failures from successful fault-injection cases
bd29ae2 test: isolate bootstrap body from MSVC DLL entrypoint conventions
```

O Pull Request permanece aberto para main em https://github.com/iblamereymon/ModernInputFix/pull/2. A integração à main depende da decisão de merge do responsável.


## Gates para a próxima atualização

Executar NATIVE_VALIDATION.md em cópias reais de GTA SA 1.0 US, SA-MP e open.mp. Cobrir foco, hotplug, DirectInput, encerramento, overlays, fallback, câmera e coexistência com outros ASIs. Medir polling físico, QPC/ETW, overhead e mouse-to-photon com instrumentação apropriada. A aprovação dos smokes de processo isolado não certifica esses gates.
