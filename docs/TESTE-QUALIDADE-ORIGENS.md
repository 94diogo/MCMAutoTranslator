# Teste de qualidade das origens e dos destinos pequenos (proposta, 27/12)

Status: a etapa 1 (sem nativo) foi rodada pelo Core com critério adotado (seção 0). A etapa 2 (revisão nativa) não será feita, segundo o Core, em nome do autor. Confirmar com o autor.

Pedido: sessão do Core, mensagem de 27/12. Motivo: o `ROTEIRO-ONDAS.md` do Core diz só "teste de tradução antes de publicar" e não define o procedimento.

## 0. Etapa 1: checagem sem nativo (ida e volta)

O autor escolheu, em 27/12, começar por uma checagem sem falante nativo. Ela roda antes da revisão humana (seção 3) e não substitui a revisão.

- **Procedimento:** cada linha de `golden/input_en.txt` (42 linhas) vai en → X → en com os modelos atuais do Core. Mede-se o chrF médio entre a entrada e a volta, e confere-se se os tokens (`%d`, `{}`, `<font>`, `\\n`) sobrevivem nas duas pontas.
- **Script:** `tools/teste_ida_volta.py` no repo do Core, commit `5a4f944` (branch `migracao-core`, só esse arquivo). Saída em `docs/testes-migracao/` do Core.
- **Resultado reportado pela sessão do Core (27/12, não conferido pelo MAT):**

| Idioma | chrF médio (ida e volta) | Modelo |
|---|---|---|
| ar | 0.657 | base-memory |
| ur | 0.671 | base-memory |
| mr | 0.613 | base-memory |
| zh_hant | 0.564 | base-memory |
| hi | 0.735 | tiny |
| bn | 0.658 | tiny |
| id | 0.720 | tiny |
| vi | 0.656 | — |
| is | 0.796 | — |
| tr | pulado: não há par en-tr | — |

Tokens: 6 de 6 conferidos em todos os idiomas que rodaram.

- **Leitura:** hi, bn e id (tiny) não ficam abaixo de ar, ur e mr (base-memory). Então essa medida não mostra que os tiny sejam piores.
- **Limite da medida:** é fraca. Linhas de uma palavra distorcem a média: "Enable" dá chrF 0.000 em vi (Bật → Pop). Por isso a etapa 1 não decide nada sozinha.
- **Critério adotado (informado pela sessão do Core em nome do autor; confirmar com o autor):** tokens 100% e chrF médio ≥ 0,55. Todos os 9 idiomas medidos passam. O piso 0,55 é o menor valor já publicado (zh_hant), e a medida é fraca (linhas de uma palavra). Esta etapa é o único teste para origens sem revisor nativo; decisão em D11 (`docs/DECISOES-MIGRACAO.md`).

## 1. O que é testado

Pares com modelo `tiny` (menor qualidade, segundo o registro da Mozilla em 25/12):

| Código | Par | Usado como | Estado no Core |
|---|---|---|---|
| hi (hindi) | en-hi | destino (pacote publicado) | 0.1.4 publicado |
| hi (hindi) | hi-en | origem | modelo no Core; fora das origens do FOMOD (`EM_DESENVOLVIMENTO`, commit d72f8f4); o pacote 0.1.4 publicado a inclui |
| bn (bengali) | en-bn | destino (pacote publicado) | 0.1.4 publicado |
| bn (bengali) | bn-en | origem | idem ao hi-en |
| id (indonésio) | id-en, en-id | origem/destino | não publicado |
| tr (turco) | tr-en, en-tr | origem/destino | não publicado |

Escopo deste teste: os quatro idiomas (bn, hi, id, tr), nos dois sentidos quando o par existe. Os destinos hi e bn entram porque já estão no ar com o `tiny`.

Fora deste teste: ar, ur, mr, zh_hant, vi e is (já têm outro procedimento no ROTEIRO ou são de outra onda).

## 2. Textos de entrada

**En → idioma (destino):** as 42 linhas de `golden/input_en.txt` do Core (interface, MCM e linhas com tokens `%d`, `{0}`, `{}`, `<font>`, `\\n`). São as mesmas linhas do golden de en-pt, para comparar.

**Idioma → en (origem):** a entrada tem de estar no idioma de origem. Proposta: o revisor nativo escreve 10 linhas em cada idioma (hi, bn, id, tr), no estilo de menu de jogo de Skyrim, com pelo menos 2 tokens (`%d`, `{}`) e 1 frase longa. O Core já usa `golden/origens-novas/input_<X>-en.txt` (1 linha por texto). Essas entradas podem ser reaproveitadas se o autor aprovar.

**Ida e volta (sanidade, T9 do goal):** cada linha en → X → en. Registra-se a volta e se o sentido se mantém.

Antes de rodar, o autor confirma:
- as 42 linhas en (são as do golden);
- as 10 linhas por idioma de origem (escritas pelo revisor, não pelo Claude).

## 3. Quem revisa

- Um falante nativo do idioma, que lê as saídas sem ver o original em inglês primeiro (leitura cega) e depois compara.
- Pode ser o autor ou alguém que ele indicar. O Claude não revisa qualidade de hindi, bengali, indonésio ou turco.
- Para cada idioma, um revisor. Se não houver nativo disponível, o idioma fica pendente e não é publicado nem decidido.

## 4. Critério de aprovação (proposta para o autor confirmar)

Nota por linha, de 0 a 2:
- **2**: natural e com o sentido certo;
- **1**: o sentido está certo, mas há erro de vocabulário ou de frase;
- **0**: sentido errado, texto quebrado, ou o token (`%d`, `{}`, `<font>`, `\\n`) perdido.

Aprovação do idioma:
1. nenhuma linha com nota 0;
2. pelo menos 80% das linhas com nota 2 (de 42 em en → X, de 10 em X → en);
3. todas as linhas com token mantêm o token (conferido por script, não só pelo revisor);
4. na ida e volta, o sentido se mantém nas linhas de nota 2.

Se um idioma não passar, ele não entra no FOMOD como origem e o destino publicado é revisto (decisão do autor).

## 5. Checagem automática (script)

Antes do revisor, um script confere:
- número de linhas de entrada e saída iguais;
- tokens presentes na saída quando estão na entrada;
- nenhuma saída vazia;
- caracteres do idioma existem na fonte usada (T1 do goal, pendente).

O script fica em `tools/` do Core e a saída em `docs/testes-migracao/`. Ele ainda não existe.

## 6. Decisões que ficam com o autor

- aprovar ou trocar os textos das seções 2;
- indicar o revisor de cada idioma;
- confirmar o critério da seção 4;
- decidir o que acontece com os destinos publicados (bn e hi em 0.1.4) se não passarem.

Nenhuma decisão sobre origens bn, hi, id e tr deve ser tomada antes deste teste.
