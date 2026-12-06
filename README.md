# ModernInputFix 0.11.0-dev

Plugin ASI Windows x86 para GTA San Andreas 1.0 US, SA-MP e open.mp. Continuação dos fontes completos 0.7.0 fornecidos, sobre a base MIT HighPollingRateFix v1.0.7 de sonochiwa.

**Build de desenvolvimento, com qualificação in-game pendente.** A 0.11 corrige ownership Raw/câmera, admissão de relatórios, formatos SDK e encerramento; acrescenta integração do ASI real e comparação MSVC Release x86. Resultados e limites atuais estão na [auditoria](AUDIT_REPORT.md) e na [matriz de conclusão](FEATURE_COMPLETION_MATRIX.md). GTA SA, SA-MP e open.mp continuam sem testes reais nesta tarefa.

Os cinco pontos continuam AimWeapon, FollowPedWithMouse legado, M16/sniper, Ped First Person e Rocket Launcher. Não há hook novo: câmera padrão e mouse look veicular preservam a resposta nativa. SensFix X/Y, invariância temporal e de aspecto são contratos desses ramos diretos; não há opção fictícia de compensação universal nem alteração de FOV. Camera Engine e BufferedInput permanecem desligados no perfil conservador. Consulte [CAMERA_ENGINE.md](CAMERA_ENGINE.md).

## Instalação e perfis

1. Use um ASI Loader x86 e coloque `ModernInputFix.asi` e `ModernInputFix.ini` na pasta do jogo ou pasta de plugins suportada pelo loader.
2. Retire o HighPollingRateFix original da mesma sessão. Os dois substituem a mesma infraestrutura.
3. O perfil normal ativa Raw Input, mas deixa BufferedInput=0 e Sensitivity.Enabled=0 até qualificação dentro do jogo e com hardware.
4. Para testar os recursos experimentais, faça backup e copie `ModernInputFix.testing.ini` sobre `ModernInputFix.ini`; reinicie o jogo. O arquivo testing não é carregado automaticamente.
5. Os pacotes Debug e Release são alternativas. Extraia e instale somente um ModernInputFix.asi.

As configurações anteriores/schema 2 foram preservadas. Não há detecção de versão/hash do GTA, alteração global de CTimer/FOV, assistência de mira ou automação de combate. O Native Fallback restaura apenas patches próprios e mantém a sensibilidade suspensa até reiniciar. Leia [configuração](docs/CONFIGURATION.md).

## Build e testes

MSVC Win32: `powershell -File tools/build-release.ps1 -Configuration Release` (ou Debug).

MinGW-w64: `bash tools/build-mingw.sh Release` (ou Debug). Opcionalmente, MINGW_ROOT aponta para prefixo local que contém `bin/`.

```
cmake -S . -B build/host -DMIF_BUILD_ASI=OFF -DMIF_BUILD_HOST_TESTS=ON
ctest --test-dir build/host --output-on-failure
python3 tools/run_feature_completion_benchmarks.py --host-smoke
```

Os testes host requerem Python 3, g++, GCC/binutils e usam doubles Win32/COM. O teste x87 tenta Linux IA32; sem suporte, usa qemu-i386 opcional (ou MIF_QEMU_I386). Se nenhum estiver disponível, CTest marca esse teste como SKIP, nunca PASS nativo. A campanha histórica 0.8 executou fragmentos em QEMU. Na validação local 0.9, x87 ficou SKIP por indisponibilidade de execução ELF32/QEMU. Sanitizers e resultados atuais estão em `validation/0.9.0/`; resultados Windows do CI ficam no relatório da versão. O runner atual suporta g++ no host e cl no Windows; versões/flags efetivamente usadas ficam no scope.json da campanha.

## Documentação da entrega

- [Revisão final PT-BR](FINAL_REVIEW_PT-BR.md): implementações, resultados e gates pendentes.
- [Camera Engine](CAMERA_ENGINE.md): fórmulas, cobertura, guardas, ownership e limites.
- [Benchmarks](BENCHMARKS.md): versões, rodadas, percentis, dispersão e resultados desfavoráveis.
- [Referências técnicas](TECHNICAL_REFERENCES.md): fontes reais, commits, licenças e descobertas.
- [Validação nativa](NATIVE_VALIDATION.md): procedimento Windows/GTA/SA-MP/open.mp.
- [Proveniência da fonte](BUILD_PROVENANCE.json). Cada pacote novo do CI contém BUILD_PROVENANCE.json e SHA256SUMS próprios, além do checksum externo do ZIP. O SHA256SUMS da raiz pertence ao arquivo histórico recebido.

Relatórios/evidências anteriores foram preservados como histórico. São resultados das respectivas versões, não certificações da 0.11. O código original usa MIT; créditos e avisos de terceiros permanecem incluídos.

## Atualização 0.9.0-dev

Isolamento de épocas dos consumidores e validação numérica da sensibilidade por rotina. Câmera e buffered permanecem sujeitos à qualificação dentro do jogo. Consulte docs/REPORT_0_9_0.md, docs/CAMERA_PATHS_0_9_0.md e docs/MANUAL_SAMP_0_9_0.md.

## Atualização 0.10.0-dev

[Relatório técnico](docs/REPORT_0_10_0.md), [guia SA-MP](docs/MANUAL_SAMP_0_10_0.md) e [benchmarks](BENCHMARKS.md). O runner histórico `tools/run_010_benchmarks.py` deve ser executado no snapshot 0.10 correspondente para comparar as três fontes fixas com /O2 /MT; requer histórico Git completo e rejeita fontes de outra versão. QPC/SRW reais não tornam a fila e os dispositivos simulados em testes físicos.

## Feature Completion — 0.11.0-dev

Registro Raw sob demanda preserva terceiros; continuidade e admissão protegem lacunas/cópias; teardown revoga Ready e clip; câmera isola ownership/rollback e recupera handover transitório. Diagnósticos dependem de writer ativo e Take mede um endpoint coerente fora da publicação sob lock. A câmera continua controlada pelo perfil de testes: qualificação GTA/SA-MP/open.mp não executada.

Consulte [auditoria](AUDIT_REPORT.md), [matriz](FEATURE_COMPLETION_MATRIX.md), [metodologia de benchmark](docs/BENCHMARK_FEATURE_COMPLETION.md) e [guia SA-MP](docs/MANUAL_SAMP_FEATURE_COMPLETION.md). Os resultados do pacote são associados ao commit/proveniência de seu CI.
