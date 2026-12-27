# Teste de qualidade das origens e dos destinos pequenos (proposta, 27/12)

Status: PROPOSTA. Nada foi rodado. Os textos, o revisor e o critério precisam de confirmação do autor antes da execução.

Pedido: sessão do Core, mensagem de 27/12. Motivo: o `ROTEIRO-ONDAS.md` do Core diz só "teste de tradução antes de publicar" e não define o procedimento.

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
