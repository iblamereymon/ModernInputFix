# ModernInputFix 0.8.0-dev

Plugin ASI Windows x86 para GTA San Andreas 1.0 US, SA-MP e open.mp. Continuação dos fontes completos 0.7.0 fornecidos, sobre a base MIT HighPollingRateFix v1.0.7 de sonochiwa.

**Build de desenvolvimento experimental.** Inclui novos ASIs Release/Debug, normalização por rotina e melhorias efetivas de processamento. Windows/GTA/SA-MP/open.mp não foram executados nesta entrega; os perfis normais mantêm os recursos sem qualificação nativa desativados.

| Área | Comportamento entregue | Evidência e limite |
|---|---|---|
| SensFix X/Y | Cinco pontos com ganho próprio: ped/rocket 3:4, follow legado/aim 2,5:4, M16/sniper 3:3. Células float estáveis e transações separadas | Planner HDE32, contratos ordenados, testes de produção e execução x87 emulada; ativação no jogo não confirmada |
| Frame independence | Cinco caminhos diretos reconstruídos sem multiplicação de counts por timestep; conservação com FPS variável | Sem patch temporal artificial; transições/automação e agenda real do GTA precisam de validação |
| Aspect/FOV | Cinco caminhos diretos usam FOV solicitado, sem aspect na fórmula de ganho | Sem multiplicador global ou opção fictícia; FOV/viewport e mods widescreen reais não testados |
| Buffered Raw Input | Mantém buffer reutilizável 4–64 KiB, 4/8/16 lotes, alinhamento WOW64, fallback e prefixos publicados; perda de lote inválido sempre registrada | Testes de fonte/doubles; Win32/WOW64/hardware não certificados |
| Overhead | Fast path sem transições de botões, cache validado por lifecycle e uma consulta de clock a menos no cap da drenagem | Duas campanhas intercaladas de cinco rodadas; ganhos sintéticos, sem promessa de FPS ou mouse-to-photon |

A descoberta P0 é que AimWeapon usa −2,5/+4 e lê o operando H **depois** de V; a busca anterior o rejeitava. A normalização agora usa 0,625 no escalar Y desse caminho. M16 não recebe o fator 3/4. A câmera livre padrão FollowPed_SA e o mouse look de veículos já usam H com coeficientes iguais nos dois eixos; não receberam compensação desnecessária. Multiplicadores personalizados abrangem os cinco pontos redirecionados, não todas as câmeras.

## Instalação e perfis

1. Use um ASI Loader x86 e coloque `ModernInputFix.asi` e `ModernInputFix.ini` na pasta do jogo ou pasta de plugins suportada pelo loader.
2. Retire o HighPollingRateFix original da mesma sessão. Os dois substituem a mesma infraestrutura.
3. O perfil normal ativa Raw Input, mas deixa BufferedInput=0 e Sensitivity.Enabled=0 até qualificação nativa.
4. Para testar os recursos experimentais, faça backup e copie `ModernInputFix.testing.ini` sobre `ModernInputFix.ini`; reinicie o jogo. O arquivo testing não é carregado automaticamente.
5. O ASI Debug em `debug/ModernInputFix.asi` é uma alternativa ao Release. Instale apenas um deles.

As configurações anteriores/schema 2 foram preservadas. Não há detecção de versão/hash do GTA, alteração global de CTimer/FOV, assistência de mira ou automação de combate. O Native Fallback restaura apenas patches próprios e mantém a sensibilidade suspensa até reiniciar. Leia [configuração](docs/CONFIGURATION.md).

## Build e testes

MSVC Win32: `powershell -File tools/build-release.ps1 -Configuration Release` (ou Debug).

MinGW-w64: `bash tools/build-mingw.sh Release` (ou Debug). Opcionalmente, MINGW_ROOT aponta para prefixo local que contém `bin/`.

```
cmake -S . -B build/host -DMIF_BUILD_ASI=OFF -DMIF_BUILD_HOST_TESTS=ON
ctest --test-dir build/host --output-on-failure
python3 tools/run_080_benchmarks.py --rounds 5
python3 verify_package.py
```

Os testes host requerem Python 3, g++, GCC/binutils e usam doubles Win32/COM. O teste x87 tenta Linux IA32; sem suporte, usa qemu-i386 opcional (ou MIF_QEMU_I386). Se nenhum estiver disponível, CTest marca esse teste como SKIP, nunca PASS nativo. Na campanha entregue ele foi executado em QEMU e passou. Sanitizers e resultados detalhados estão em `validation/0.8.0/`.

## Documentação da entrega

- [Revisão final PT-BR](FINAL_REVIEW_PT-BR.md): implementações, resultados e gates pendentes.
- [Camera Engine](CAMERA_ENGINE.md): fórmulas, cobertura, guardas, ownership e limites.
- [Benchmarks](BENCHMARKS.md): versões, rodadas, percentis, dispersão e resultados desfavoráveis.
- [Referências técnicas](TECHNICAL_REFERENCES.md): fontes reais, commits, licenças e descobertas.
- [Validação nativa](NATIVE_VALIDATION.md): procedimento Windows/GTA/SA-MP/open.mp.
- [Proveniência](BUILD_PROVENANCE.json) e SHA256SUMS: binários novos e integridade do pacote.

Relatórios/evidências anteriores foram preservados como histórico. São resultados das respectivas versões, não certificações da 0.8. O código original usa MIT; créditos e avisos de terceiros permanecem incluídos.
