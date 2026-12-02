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

Uma revisão independente da branch confirmou a resolução da preservação dos arquivos históricos e a ausência de outras divergências inesperadas nos 1.083 arquivos preservados, considerando as seis mudanças de infraestrutura então existentes. A revisão final em 42f5d8f também aprovou as correções MSVC, sem novos achados importantes ou críticos.

## Resultados da execução atual

O CTest local Linux concluiu 13 suítes aprovadas, zero falhas e uma ignorada, x87_execution. A geração dos casos x87 passou, mas a execução ELF32 estava indisponível e QEMU não estava instalado. Esse resultado não comprova ABI Windows.

Os resultados nativos por commit estão no workflow ModernInputFix development checks e no PR https://github.com/iblamereymon/ModernInputFix/pull/2. Consulte o HEAD do PR. As anotações Verified native package e Native CTest publicam hashes e resultados somente depois das verificações. O relatório de entrega na conversa registra a execução final e eventuais bloqueios.

## Gates para a próxima atualização

Executar NATIVE_VALIDATION.md em cópias reais de GTA SA 1.0 US, SA-MP e open.mp. Cobrir foco, hotplug, DirectInput, encerramento, overlays, fallback, câmera e coexistência com outros ASIs. Medir polling físico, QPC/ETW, overhead e mouse-to-photon com instrumentação apropriada. A aprovação dos smokes de processo isolado não certifica esses gates.
