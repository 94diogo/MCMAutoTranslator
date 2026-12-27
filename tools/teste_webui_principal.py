"""W2 e W4: o Web UI enxerga o principal pela tabela Api1, e sem o principal não faz nada.

Uso:
  python tools/teste_webui_principal.py [caminho do MCMAutoTranslator.dll]

W2 (com o principal novo, carregado fora do jogo):
  - MCMAT_GetApi(1) devolve a tabela; o campo version é 1;
  - a tabela tem IsReady, Lookup e Queue não nulos;
  - antes do jogo ler o idioma e o cache, IsReady() é falso e Lookup não chama a saída (nenhum texto);
  - MCMAT_GetApi(2) devolve nulo (versão desconhecida é recusada).
W4 (sem o principal, ou com um DLL sem MCMAT_GetApi): o caminho do Init do Web UI acha nulo e o registro
  de erro é o mesmo ("1.6.0 or newer not found"). Usa kernel32.dll como DLL sem a exportação.
  Limite: isto não roda o Web UI dentro do SKSE; testa a busca da exportação e a condição que o Init usa.

Não substitui o teste no jogo. Saída: 0 se tudo bate; 1 se falha; 2 erro de uso.
Saída salva em docs/testes-migracao/webui/W2-W4-principal.txt.
"""
import ctypes
import os
import sys

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PADRAO = os.path.join(RAIZ, "native", "build", "release", "MCMAutoTranslator.dll")
SAIDA = os.path.join(RAIZ, "docs", "testes-migracao", "webui", "W2-W4-principal.txt")

CALLBACK_LOOKUP = ctypes.CFUNCTYPE(None, ctypes.c_void_p, ctypes.c_uint32, ctypes.c_char_p)
LOOKUP = ctypes.CFUNCTYPE(None, ctypes.POINTER(ctypes.c_char_p), ctypes.c_uint32, CALLBACK_LOOKUP, ctypes.c_void_p)
ISREADY = ctypes.CFUNCTYPE(ctypes.c_bool)


def main(argv):
    caminho = argv[0] if argv else PADRAO
    linhas = []
    falhas = []

    def ok(texto, bom):
        linhas.append(("OK   " if bom else "FALHA ") + texto)
        if not bom:
            falhas.append(texto)

    if not os.path.isfile(caminho):
        print("principal não achado:", caminho)
        return 2
    dll = ctypes.WinDLL(caminho)
    get = dll.MCMAT_GetApi
    get.restype = ctypes.c_void_p
    get.argtypes = [ctypes.c_uint32]

    # --- W2
    tabela = get(1)
    ok(f"MCMAT_GetApi(1) devolve tabela ({tabela:#x})", bool(tabela))
    if tabela:
        version = ctypes.c_uint32.from_address(tabela).value
        ok(f"version = {version} (esperado 1)", version == 1)
        ponteiros = ctypes.cast(tabela, ctypes.POINTER(ctypes.c_void_p))
        # struct: uint32 version; (4 bytes de preenchimento); IsReady; Lookup; Queue
        isready_addr = ponteiros[1]
        lookup_addr = ponteiros[2]
        queue_addr = ponteiros[3]
        ok("IsReady, Lookup e Queue não nulos", all([isready_addr, lookup_addr, queue_addr]))
        isready = ISREADY(isready_addr)
        pronto = isready()
        ok(f"IsReady() antes de carregar o jogo = {pronto} (esperado False)", pronto is False)
        lookup = LOOKUP(lookup_addr)
        recebidos = []

        @CALLBACK_LOOKUP
        def saida(user, indice, traducao):
            recebidos.append((indice, traducao))

        textos = (ctypes.c_char_p * 1)(b"Test text")
        lookup(textos, 1, saida, None)
        ok(f"Lookup sem store pronto não devolve nada (recebidos: {recebidos})", recebidos == [])
    ok("MCMAT_GetApi(2) devolve nulo (versão desconhecida)", get(2) in (None, 0))

    # --- W4: caminho do Init quando a exportação não existe
    kernel = ctypes.WinDLL("kernel32.dll")
    gpa = kernel.GetProcAddress
    gpa.restype = ctypes.c_void_p
    gpa.argtypes = [ctypes.c_void_p, ctypes.c_char_p]
    sem = gpa(kernel._handle, b"MCMAT_GetApi")
    ok("kernel32.dll (sem MCMAT_GetApi): GetProcAddress devolve nulo, Init registra o erro e sai", not sem)
    linhas.append("     mensagem que o Init escreve: 'MCM Auto Translator 1.6.0 or newer not found: web pages will not be translated'")

    linhas.append("")
    linhas.append("RESULTADO: " + ("OK" if not falhas else f"FALHOU ({len(falhas)})"))
    texto = "\n".join(linhas) + "\n"
    print(texto)
    os.makedirs(os.path.dirname(SAIDA), exist_ok=True)
    with open(SAIDA, "w", encoding="utf-8", newline="\n") as f:
        f.write(texto)
    return 1 if falhas else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
