## Build atual 0.11.0-dev

Use os comandos atuais do AGENTS.md e o workflow .github/workflows/ci.yml para MSVC Win32 Debug/Release e MinGW. Os pacotes CI são instalados por CMake, recebem proveniência medida e têm todos os hashes reconferidos. O helper tools/package-release.py exige os ASIs novos na raiz/debug e seus hashes reais na proveniência atual; ele atualiza `validation/<versão>/source-manifest.json`. Use `release.asi_sha256` e `debug.asi_sha256` para os binários: no formato atual, `sha256` é o hash do ZIP, não do ASI. Os hashes dos pacotes anteriores não qualificam um binário novo. Abaixo ficam instruções históricas com versões e evidências próprias.

Depois de extrair um pacote-fonte recém-gerado pelo helper, rode `python3 verify_package.py --strict-inventory`: além dos hashes, o inventário deve coincidir com o ZIP. Sem essa opção, o verificador confere os arquivos listados sem rejeitar arquivos locais extras (por exemplo, um log gerado após o teste).

## Build 0.8.0-dev

Use CMake Windows x86, Release/Debug: `bash tools/build-mingw.sh Release` ou `powershell -File tools/build-release.ps1 -Configuration Release`. MinGW local: MINGW_ROOT é o prefixo que contém bin/. O teste x87 do host é opcional (Linux IA32 ou qemu-i386); ausência é SKIP, não validação nativa.

`python3 tools/package-release.py` empacota os ASIs já verificados na raiz/debug, exige versão/hash compatíveis com BUILD_PROVENANCE.json, atualiza manifests e verifica o ZIP completo. Ao recompilar com outra toolchain, atualize a proveniência com as ferramentas/logs/resultados reais antes de empacotar; não reutilize metadados desta campanha como se fossem da nova.

Procedimento Windows/GTA: [NATIVE_VALIDATION](../NATIVE_VALIDATION.md). Documentação de build anterior preservada abaixo.

# Build and verification — 0.7.0-dev

CMake 3.21+, C++17, Windows x86. New binaries were cross-compiled with MinGW-w64 GCC 14-posix,
CMake 3.31.6 and Ninja on Linux, not executed on Windows.

MSVC: run `powershell -ExecutionPolicy Bypass -File tools/build-release.ps1 -Configuration Release`
from a machine with Visual Studio C++ desktop tools. Debug is also supported.
MinGW: `bash tools/build-mingw.sh Release` or Debug. Optional MINGW_ROOT points to a prefix containing bin/.
The source contains its existing MinHook dependency; no network fetching is required for a normal build.

Portable tests:

```
cmake -S . -B build/host -DMIF_BUILD_ASI=OFF -DMIF_BUILD_HOST_TESTS=ON
ctest --test-dir build/host --output-on-failure
python3 tools/run_070_tests.py --sanitize
python3 tools/run_integrity_tests.py --sanitize thread
python3 tools/run_070_benchmarks.py
python3 tools/verify_pe.py ModernInputFix.asi
python3 tests/tooling/test_verify_pe.py ModernInputFix.asi -v
python3 verify_package.py
```

Host test runners require g++ and Python 3. Under a ptrace-based environment, LSan cannot execute;
use ASAN_OPTIONS=detect_leaks=0 for ASan/UBSan tests and explicitly report that leak detection was unavailable.
The operand planner harness excludes alignment sanitization for the existing x86 HDE decoder;
other 0.7 tests retain alignment checks. No vendor code was changed.

Release/Debug resource version is 0.7.0.0. CMake explicitly tracks version.h as a .rc object dependency
because an incremental windres build otherwise retained a stale 0.6 version resource.
PE validation checks i386/PE32 DLL, imports, relocations, resources, ASLR and DEP/NX.
A compile or PE inspection is not Windows/game execution. Runtime ABI, ASI loading, focus/hotplug and camera guards need native checks.
Current evidence is in validation/0.7.0; earlier directories/reports are historical.
