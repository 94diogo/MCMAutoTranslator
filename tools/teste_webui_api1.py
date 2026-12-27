"""W1: compara a tabela Api1 (MCMAT_GetApi) do principal novo com a do principal 1.9.3.

Uso:
  python tools/teste_webui_api1.py [commit_base]

commit_base: commit do 1.9.3 (padrão: o último commit que mexe em releases/1.9.3/SHIPPED-MANIFEST.json).
Compara, do commit base e da árvore de trabalho:
  - native/include/MCMAutoTranslatorAPI.h (struct Api1, assinaturas, ordem)
  - native/src/Api.cpp (funções que a tabela aponta e MCMAT_GetApi)
e procura qualquer função "Route" exportada (o prompt cita Route; não deve existir).

Saída: 0 se a tabela e as exportações não mudaram; 1 se mudaram (diff impresso); 2 erro de uso.
A saída também vai para docs/testes-migracao/webui/W1-diff-api1.txt.
"""
import difflib
import os
import re
import subprocess
import sys

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ARQUIVOS = ["native/include/MCMAutoTranslatorAPI.h", "native/src/Api.cpp"]
SAIDA = os.path.join(RAIZ, "docs", "testes-migracao", "webui", "W1-diff-api1.txt")


def git(*args):
    return subprocess.run(["git", "-C", RAIZ, *args], capture_output=True, text=True, encoding="utf-8").stdout


def commit_base():
    return git("log", "-1", "--format=%H", "--", "releases/1.9.3/SHIPPED-MANIFEST.json").strip()


def arquivo_no_commit(commit, caminho):
    return git("show", f"{commit}:{caminho}")


def assinatura_api1(texto):
    """Campos da struct Api1, na ordem em que aparecem."""
    m = re.search(r"struct Api1\s*\{(.*?)\};", texto, re.S)
    if not m:
        return None
    campos = []
    for linha in m.group(1).splitlines():
        linha = linha.split("//")[0].strip()
        if linha:
            campos.append(linha)
    return campos


def exportacoes(texto):
    return sorted(set(re.findall(r'__declspec\(dllexport\)[^\n]*?\b(MCMAT_\w+)\s*\(', texto)))


def main(argv):
    base = argv[0] if argv else commit_base()
    if not base:
        print("não achei o commit do 1.9.3")
        return 2
    linhas = [f"Commit base (1.9.3): {base}", ""]
    mudou = False
    for caminho in ARQUIVOS:
        antigo = arquivo_no_commit(base, caminho)
        with open(os.path.join(RAIZ, caminho), encoding="utf-8") as f:
            novo = f.read()
        linhas.append(f"== {caminho}")
        if antigo == novo:
            linhas.append("   igual ao 1.9.3 (nenhuma linha diferente)")
        else:
            mudou = True
            linhas.append("   DIFERENTE do 1.9.3:")
            linhas.extend("   " + l.rstrip("\n") for l in difflib.unified_diff(
                antigo.splitlines(), novo.splitlines(), "1.9.3", "novo", lineterm=""))
        sa, sn = assinatura_api1(antigo), assinatura_api1(novo)
        linhas.append(f"   struct Api1 (1.9.3): {sa}")
        linhas.append(f"   struct Api1 (novo):  {sn}")
        if sa != sn:
            mudou = True
            linhas.append("   >> assinatura da tabela mudou")
        ea, en = exportacoes(antigo), exportacoes(novo)
        linhas.append(f"   exportações (1.9.3): {ea}")
        linhas.append(f"   exportações (novo):  {en}")
        if ea != en:
            mudou = True
            linhas.append("   >> exportações mudaram")
        linhas.append("")

    rota = subprocess.run(["git", "-C", RAIZ, "grep", "-n", "-E", r"MCMAT_\w*Route|Api1.*Route", "--", "native"],
                          capture_output=True, text=True, encoding="utf-8").stdout.strip()
    linhas.append("Route exportada pelo principal: " + ("NÃO (nenhuma linha)" if not rota else "SIM\n" + rota))
    linhas.append("")
    linhas.append("RESULTADO: " + ("MUDOU (decidir C3)" if mudou else "tabela e exportações iguais ao 1.9.3 (C2)"))

    texto = "\n".join(linhas) + "\n"
    os.makedirs(os.path.dirname(SAIDA), exist_ok=True)
    with open(SAIDA, "w", encoding="utf-8", newline="\n") as f:
        f.write(texto)
    print(texto)
    return 1 if mudou else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
