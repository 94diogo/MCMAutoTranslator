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
