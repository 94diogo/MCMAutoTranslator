# Decisões da migração para o Auto Translation Core

## D1 — Regressão dos pacotes antigos de 1.9.3 (Etapa 0.2)

Problema: a DLL principal (Engine.cpp desde 5ab4cd9, 1.9.0) só carrega `TranslationCore.dll` de `Data\SKSE\Plugins\TranslationCore`. Os 11 pacotes antigos de 1.9.3 não trazem essa pasta; trazem `mcmat_translator.dll` e `models/` em `SKSE\Plugins\MCMAutoTranslator` (confirmado em 0.1 com o zip de polonês: sem `TranslationCore` em nenhum caminho).

Opções:
- (a) Os pacotes antigos passam a depender do núcleo, como os leves. Exige o núcleo das 11 línguas (Etapa 3) antes de qualquer correção funcionar, e o pacote antigo fica quebrado até lá.
- (b) A DLL principal volta a usar o motor próprio (`mcmat_translator.dll`, ABI antiga, do commit anterior a 5ab4cd9) quando `TranslationCore.dll` não existe. Funciona com os pacotes já publicados, sem depender de nada novo.

Escolha: **(b), como ponte.** É a opção mais conservadora: corrige a regressão sem mudar pacote publicado nem a API v1 do núcleo. A ponte sai quando as 11 línguas tiverem núcleo e o pacote antigo for migrado (Etapa 3 e Etapa 4 do PLANO.md).

Regras da ponte:
- O núcleo tem prioridade. Se `TranslationCore.dll` existe e carrega, é usado.
- Sem o núcleo, usa `mcmat_translator.dll` da pasta do mod, com os modelos de `models/`, como antes de 1.9.0.
- Se nenhum dos dois existe ou carrega, registra erro claro no log e não trava (teste T11).
- Os dois caminhos ficam atrás da mesma interface `mcmat::engine::Translate`.

Status: decidido em 27/12/2026. Implementação pendente (Engine.cpp, Etapa 0.2).


## D2 - Golden pt-BR: núcleo difere da ponte em 3 linhas (27/12/2026)

- Evidência: `docs/testes-migracao/golden-pt-BR/RESULTADO.txt`. Ponte = golden anterior (42/42). Núcleo = 39/42.
- Causa: a proteção de tokens do núcleo (`f7f6af8`, 26/12). As 3 linhas diferentes têm `%d` ou `{}`. O golden de en-pt não foi regenerado depois desse commit.
- Opção conservadora adotada: não mudar o núcleo nem o golden nesta etapa. A ponte fica igual ao golden anterior.
- Pendente de aprovação do autor: (a) aceitar a proteção e regenerar o golden de en-pt, ou (b) reverter a proteção só para `{}`. A linha 28 ficou pior ("Certamente você quer continuar?"), por isso não é troca automática.

## D3 - Arquivo único do MAT: sem motor e sem modelos (27/12/2026)

- O zip 2.0.0 (1,10 MB) não traz `mcmat_translator.dll`, `models\` nem `fonts_en.swf`. Motor e modelos vêm do Auto Translation Core, um arquivo por idioma.
- Consequência: todo idioma precisa do Core do próprio idioma. A ponte D1 não tem motor para responder no zip novo. Ela só age se a pessoa mantém os arquivos antigos.
- Opção conservadora: a DLL 2.0.0 mantém a ponte (D1), mas o zip não a alimenta. Remover a ponte fica para depois que os pacotes do Core estiverem publicados.

## D4 - Escolha do idioma no instalador (27/12/2026)

- O instalador pergunta o idioma (uma opção entre 19) e depois o que traduzir (textos do MCM, nomes na lista, ou os dois). Cada escolha copia uma pasta `Options\<código>\<opção>` com o `[General] Language` certo e a lista de palavras do idioma.
- Um zip só não consegue carregar um INI por idioma sem essas pastas, por isso a estrutura tem 19 pastas Common e 57 combinações de INI.

## D5 - Texto do instalador em inglês (27/12/2026)

- Um arquivo só tem um instalador, então o texto é em inglês (idioma comum da página). Os nomes dos idiomas ficam no próprio idioma.
- Os textos antigos em 11 idiomas (`tools/package.py`, `FOMOD_TEXT`) ficam sem uso no pacote único. Continuam no script antigo, que não foi removido.
- Idiomas novos sem revisor nativo: o texto do instalador não foi traduzido para eles. Mudar isso depende de quem revisar.

## D6 - Polonês: fontconfig só na opção polonesa (27/12/2026)

- A pasta `Interface\fontconfig.txt` (fonts_pl.swf) entra só quando a pessoa escolhe polonês. Assim o comportamento de 1.8.1 não muda para os outros idiomas.

## D7 - Pacotes do núcleo: versão 0.2.0 para os 19 idiomas (27/12/2026)

- Os 19 zips saem como 0.2.0. CORREÇÃO (27/12, após verificação do Core): a DLL não mudou. A DLL do build atual (sha256 74d74ee1...) é a mesma dentro do zip 0.1.1, que já tem a proteção de tokens. A versão 0.2.0 é só número de versão, não exigência da DLL. Pendente de decisão do autor: manter 0.2.0 ou voltar para 0.1.x (os 8 idiomas novos já estão publicados em 0.1.4).
- ATUALIZAÇÃO (27/12, informada pela sessão do Core em nome do autor, não por mensagem direta dele): manter 0.1.x e não usar 0.2.0. Os zips de 0.2.0 em `releases\` precisam ser refeitos com a versão 0.1.x antes de qualquer uso. Confirmar com o autor.
- ATUALIZAÇÃO 2 (27/12, informada pela sessão do Core, verificada no disco): os 11 pacotes ainda não publicados foram refeitos como 0.1.4 (pt, ru, ja, zh, es, ko, it, de, fr, en, pl), com as origens bn, hi, id e tr. Os zips 0.2.0 continuam em `releases\`, sem apagar. Os 8 idiomas novos já publicados em 0.1.4 não foram tocados.
- Os 19 zips estão em `releases\<código>\` (fora do Git). Não foram copiados para a pasta de scratchpad: são 19 × 460 MB.
- Nada foi publicado no Nexus.

## D8 - Origens sem teste de qualidade ficam fora do FOMOD (27/12/2026)

- Bengali, hindi, indonésio e turco (`tiny`) não entram como origem em nenhum pacote. ROTEIRO-ONDAS.md pede teste de qualidade antes de publicar. Os pares X-en continuam no núcleo.
- ATUALIZAÇÃO (27/12, informada pela sessão do Core em nome do autor, não por mensagem direta dele): bengali, hindi, indonésio e turco ficam no FOMOD dos pacotes como origem. O motivo para tirá-los era o teste com revisor nativo, que não será feito. A decisão de D8 fica revogada. Consequência para o Core: `EM_DESENVOLVIMENTO` em `tools/gera_pacote_nucleo.py` precisa ser esvaziado e os zips refeitos; isso é do Core. Confirmar com o autor.
- Histórico (antes da atualização): a regra era tirar essas origens até o teste de qualidade; o teste agora é o sem nativo (D11).
- ATUALIZAÇÃO 2 (27/12, verificada no disco do Core): `EM_DESENVOLVIMENTO = set()` em `tools/gera_pacote_nucleo.py`, sem commit no Core (alteração no working tree do Core, a cargo da sessão do Core).

## D9 - Textos do instalador dos 9 idiomas antigos sem revisor nativo (27/12/2026)

- Os textos do FOMOD de pt, ru, ja, zh, es, ko, it, de e fr foram escritos por mim, no mesmo formato dos textos dos 8 idiomas novos. Inglês e polonês também. Nenhum foi revisado por falante nativo.
- Risco: frase estranha no instalador. Quem revisar pode trocar em `TEXTOS` de `tools/gera_pacote_nucleo.py` e regerar o zip (são 19 zips de 460 MB, leva uns 10 minutos).

## D10 - Lote de Translate: 10 linhas por chamada (medição 27/12/2026)

- Medido com `tc_translate` no modelo en-pt, em entradas de 1, 10, 42 e 200 linhas (mediana de 3 rodadas). Carga do modelo: 0,13 s. Custo por linha: 9,2 ms.
- Lote de 10 segura o `apiMutex` cerca de 0,09 s por chamada. Lote de 42, 0,39 s. Lote de 200, 1,84 s.
- Recomendação: lotes de até 10 linhas no MAT. O número foi medido com as checagens de pacote rodando em paralelo, então é um pouco alto. Medição pelo jogo ainda não feita.

## D11 - Critério do teste de origens sem revisor nativo (27/12/2026)

- Adotado (informado pela sessão do Core em nome do autor): tokens 100% e chrF médio >= 0,55 na ida e volta en→X→en (42 linhas de `golden/input_en.txt`).
- Resultado reportado pelo Core: ar 0,657; ur 0,671; mr 0,613; zh_hant 0,564; hi 0,735; bn 0,658; id 0,720; vi 0,656; is 0,796. Todos passam. tr não tem par en-tr e fica de fora.
- Ressalva: o piso 0,55 é o menor valor já publicado (zh_hant), e a medida é fraca (linhas de uma palavra distorcem a média; "Enable" dá 0,000 em vi).
- Detalhe em `docs/TESTE-QUALIDADE-ORIGENS.md`, seção 0. Confirmar com o autor.
