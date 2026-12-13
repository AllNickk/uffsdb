# Relatório: implementação do tipo DATE no UFFSDB

**Integrantes:** Alexander Souza, Eduardo Oliveira, Gabriel Menoncin, Giordana Martins e Tainara Bernardi

**Branch de partida:** `feat_26_2`

---

## 1. Objetivo

Implementar o tipo de dado **DATE** no UFFSDB. Os requisitos eram:

- o parser deve aceitar `date` no `CREATE TABLE`;
- a cláusula `WHERE` deve tratar datas.

Além disso, para o tipo ser utilizável de verdade, também tratamos:
- `INSERT` (validação e gravação);
- `SELECT` (exibição);
- `UPDATE`;
- chaves primária e estrangeira com coluna date.

Exemplo do resultado final:

```sql
create table pessoa (id int primary key, nome varchar(20), nascimento date);
insert into pessoa values (1, 'Ana', '2001-07-23');
insert into pessoa (id, nome) values (2, 'Davi');          -- data omitida fica NULL
select * from pessoa where nascimento > '2000-01-01';
update pessoa set nascimento = '1995-06-15' where id = 2;
```

---

## 2. Estratégia

### 2.1 Letra do tipo: `'T'`
No UFFSDB, cada tipo de coluna é identificado por **uma letra** no esquema da tabela: `'I'` (int), `'D'` (double), `'S'` (varchar) e `'C'` (char). A letra natural para date seria `'D'`, mas ela já é usada pelo double. Por isso escolhemos **`'T'`** (de *time*). A constante `TIPO_DATA` em `data.h` documenta essa escolha.

### 2.2 Como a data é guardada no disco: int `AAAAMMDD`
A data é gravada como um **`int` de 4 bytes** no formato `AAAAMMDD`:

```
'2024-03-15'  ->  20240315
```

Escolhemos esse formato por três motivos:
1. **A ordem dos números é a ordem do calendário.** `20240315 < 20240401` porque 15/03/2024 vem antes de 01/04/2024. Assim, `<`, `>`, `=` etc. viram comparações simples entre inteiros.
2. **O sistema já sabe ler e gravar `int`.** A data reaproveita o mesmo tamanho (4 bytes) e o mesmo jeito de copiar bytes.
3. **É fácil converter nos dois sentidos** com contas simples: `ano*10000 + mes*100 + dia` para montar, e divisão e resto (`/` e `%`) para separar.

### 2.3 Formato que o usuário escreve: `'AAAA-MM-DD'`
É o formato ISO 8601, o mesmo do PostgreSQL. A data é escrita entre aspas simples. Mês e dia podem ter 1 ou 2 dígitos (`'2024-3-5'` também é aceito). A data é **validada de verdade**:
- meses com 30 ou 31 dias;
- fevereiro com 28 dias, ou 29 em ano bissexto pela regra do calendário gregoriano (divisível por 4, exceto séculos não divisíveis por 400);
- ano entre 1 e 9999.

### 2.4 Padronização do texto no INSERT
Antes de gravar, o texto é **padronizado**: `'2024-3-5'` vira `'2024-03-05'`. Isso é importante porque o UFFSDB verifica a chave primária com uma **árvore B+ que guarda o valor em texto**. Com o texto padronizado, `'2024-3-5'` e `'2024-03-05'` viram a mesma chave, e a detecção de PK duplicada funciona sem precisar mexer na árvore B+. A mesma ideia vale para a FK.

### 2.5 Data omitida vira NULL
Os outros tipos, quando não aparecem no `INSERT`, recebem `0`, `0.0` ou `""`. Para data não existe um "zero" que faça sentido, então a coluna date omitida fica **NULL**, como no SQL padrão. Na exibição aparece `NULL`, e no `WHERE` um NULL nunca satisfaz uma comparação.

### 2.6 WHERE: um terceiro tipo de valor, `DATA`
O avaliador de expressões do WHERE (`Expressao.c`) só conhecia **STRING** e **VALUE_NUMBER**, e recusava compará-los entre si. Criamos um terceiro tipo, **`DATA`**:
- **A coluna date vira `DATA`.** O valor dela é o int `AAAAMMDD`.
- **O literal `'2000-01-01'` continua chegando como STRING.** Quando ele é comparado com uma `DATA`, é convertido para int pela mesma função usada no INSERT.
- **A comparação é feita entre os dois inteiros.**
- **Proibido:** comparar data com número (`nascimento > 20000101`) e fazer conta com data (`nascimento + 1`), porque somar 1 a `20240131` daria `20240132`, uma data que não existe. Os dois casos dão erro com mensagem clara.

---

## 3. Ambiente e correção de compatibilidade (MSYS2)

Desenvolvemos e testamos no **Windows com MSYS2**, ambiente "MSYS", com os pacotes `gcc make flex bison libreadline-devel ncurses`.

O projeto compilou, mas os comandos `\t` e `\d` não encontravam as tabelas criadas. A causa era o `fopen(arquivo, "a+b")`:
- na biblioteca C do Linux (glibc), a **leitura** começa no início do arquivo;
- na biblioteca do MSYS2 (newlib), a leitura começa no **fim** do arquivo, então o dicionário de dados era lido "vazio".

**Correção:** criamos em `misc.c` a função `abreArquivoAppend()`, que faz o `fopen(..., "a+b")` e depois um `rewind()`. Ela substituiu as 15 chamadas `fopen(..., "a+b")` em `database.c`, `dictionary.c` e `sqlcommands.c`. No Linux o comportamento continua igual, porque lá a leitura já começava no início.

Também adicionamos `Fonte/uffsdb.exe` ao `.gitignore`, pois no Windows o executável ganha a extensão `.exe`.

---

## 4. Etapas e commits

O trabalho foi feito em etapas, com um commit por etapa:

| Commit | Etapa | Arquivos |
|---|---|---|
| `ea7e2ce` | Correção do `fopen "a+b"` para o MSYS2 (seção 3) | `.gitignore`, `database.c`, `dictionary.c`, `misc.c`, `misc.h`, `sqlcommands.c` |
| `b33eb8c` | 1: tipo `date` no `CREATE TABLE` | `interface/lex.l`, `interface/yacc.y` |
| `73218ec` | 2: funções para validar e converter datas | `data.c` (novo), `data.h` (novo) |
| `1ccd65b` | 3: `INSERT` com coluna date | `sqlcommands.c`, `dictionary.c`, `macros.h` |
| `aef49fd` | 4: `SELECT` mostrando as datas | `sqlcommands.c`, `misc.c` |
| `7ce9d85` | 5: `WHERE` com datas | `Expressao.c`, `Expressao.h`, `sqlcommands.c` |
| `2992ce0` | 6: `UPDATE` de data e chaves com date | `sqlcommands.c` |

> **Observação sobre o commit `ea7e2ce`:** sem querer, ele também levou duas linhas da Etapa 1: o tamanho da coluna `'T'` no `createTable` (`sqlcommands.c`) e a exibição `date` no `printTable` (`dictionary.c`). Isso aconteceu porque os arquivos inteiros foram adicionados ao commit. Preferimos não reescrever o histórico, que já estava publicado, e registrar aqui.

### Etapa 1: tipo `date` no `CREATE TABLE`
- **`interface/lex.l`:** nova regra `(?i:DATE) return DATE;`. O `(?i:...)` faz aceitar `date`, `DATE`, `Date` etc.
- **`interface/yacc.y`:** novo token `DATE` e nova alternativa na regra `type`: `DATE {setColumnTypeCreate('T');}`.
- **`sqlcommands.c` (`createTable`):** coluna `'T'` ocupa `sizeof(int)` (4 bytes).
- **`dictionary.c` (`printTable`):** o comando `\d tabela` mostra o tipo como `date`.

### Etapa 2: funções de data (`data.c` / `data.h`, arquivos novos)
Funções independentes do resto do banco, que podem ser testadas sozinhas:

| Função | O que faz |
|---|---|
| `ehAnoBissexto(ano)` | Regra do calendário gregoriano |
| `diasNoMes(mes, ano)` | 28/29/30/31, ou 0 se o mês for inválido |
| `dataValida(ano, mes, dia)` | Confere se a data existe no calendário |
| `textoParaData(texto, &data)` | `'AAAA-MM-DD'` (com ou sem aspas) → int `AAAAMMDD`; retorna 0 se o texto for inválido |
| `dataParaTexto(data, texto)` | int `AAAAMMDD` → `"AAAA-MM-DD"` |

A leitura do texto é feita caractere por caractere, sem `sscanf`. Assim é possível recusar exatamente o que não é válido: ano sem 4 dígitos, separador diferente de `-`, sobra de caracteres no fim, aspa sem fechar etc.

### Etapa 3: `INSERT`
- **`sqlcommands.c`:**
  - **`typesCompatible`:** coluna `'T'` aceita valor do tipo `'S'` (a data é digitada entre aspas, então o parser a entrega como string) ou `'T'`.
  - **`normalizaValorData` (nova):** valida com `textoParaData` e troca o texto pela forma padrão `AAAA-MM-DD` (seção 2.4). É chamada nos **dois caminhos** da função `insert()`, com e sem lista de colunas.
  - **`getInsertedValue`:** coluna date omitida → `COLUNA_NULL` (seção 2.5).
  - **`finalizaInsert`:** novo bloco `'T'` converte o texto em int e grava 4 bytes com `memcpy`, como já era feito para int e double.
- **`dictionary.c` (`insereValor`):** `nTam = n` também para `'T'`. Antes, a variável ficava sem valor para tipos que não fossem `S`, `I` ou `C`.
- **`macros.h`:** novo código de erro `ERRO_NO_TIPO_DATA` (-23).

### Etapa 4: `SELECT`
- **`buffer.c` não precisou mudar:** `getPage` copia os bytes de cada coluna pelo tamanho, sem olhar o tipo.
- **`sqlcommands.c`:**
  - **`adcResultado`:** caso `'T'` copia o int.
  - **`printConsulta`:** caso `'T'` converte com `dataParaTexto` e imprime. A largura da coluna (10) é exatamente o tamanho de `AAAA-MM-DD`.
- **`misc.c` (`drawline`, usada só em `make debug`):** caso `'T'`. Antes devolvia `ERRO_IMPRESSAO`.
- **NULL:** o `NULL` já era tratado antes do tipo, então funcionou sem código novo.

### Etapa 5: `WHERE`
- **`Expressao.h`:** `#define DATA 12` e códigos de retorno da validação (`EXP_OK`, `EXP_TIPOS_DIFERENTES`, `EXP_ERRO_DATA`).
- **`Expressao.c`:**
  - **`buscaTipoObjecto` e `substitui`:** coluna `'T'` → `DATA`.
  - **`converter`:** caso `'T'` copia o int de 4 bytes. **Antes a data era lida como `double` de 8 bytes**, o que dava lixo e lia memória fora do valor.
  - **`validaExp` (+ funções auxiliares):** DATA combina com DATA e com STRING; DATA com número, ou DATA em conta aritmética, gera `EXP_ERRO_DATA`.
  - **`relacoes` (+ `operandoParaData` e `aplicaRelacional`):** se um dos lados é DATA, os dois são convertidos para int e comparados. Data inválida no literal dá erro, e a função retorna `NULL`.
- **`sqlcommands.c`:**
  - **`novoResWhere`:** caso `DATA` copia o int. Sem isso, a data cairia no caso do booleano, que copia só 1 byte.
  - **`handleTableOperation`:** se o WHERE tem erro, a consulta para. Antes, a mensagem de erro se repetia uma vez para cada linha da tabela.
- Como `SELECT`, `DELETE` e `UPDATE` usam o mesmo avaliador, **os três passaram a aceitar datas no WHERE**.

### Etapa 6: `UPDATE` e chaves
- **`validaTypesUpdate`:** valida a nova data com `textoParaData`.
- **`op_update`:**
  - **Caso `'T'`:** grava o int `AAAAMMDD`. Antes, caía no `else`, que gravava o **texto cru**: os bytes de `"2002"` virariam o int.
  - **Byte de NULL:** zera o byte de NULL da coluna atualizada. Sem isso, uma data que era NULL continuava aparecendo como NULL depois do UPDATE.
- **`verificaChaveFK` / `verificaChavePK`:** caso `'T'`. Usado quando a coluna referenciada não tem índice B+; antes sempre dava "invalid reference".
- **`tipoDaColuna` (nova) + `createTable`:** se a FK ou a coluna referenciada for date, **as duas** precisam ser date. Antes era possível criar uma FK `int` apontando para uma `date`, e nenhum valor jamais bateria.
- **UPDATE em PK ou FK:** o sistema já proibia isso para todos os tipos, e continua proibindo.

---

## 5. Resumo dos arquivos

| Arquivo | Situação | Etapas |
|---|---|---|
| `Fonte/data.c` | **criado** | 2 |
| `Fonte/data.h` | **criado** | 2 |
| `Fonte/interface/lex.l` | alterado | 1 |
| `Fonte/interface/yacc.y` | alterado | 1 |
| `Fonte/sqlcommands.c` | alterado | correção MSYS2, 1, 3, 4, 5, 6 |
| `Fonte/dictionary.c` | alterado | correção MSYS2, 1, 3 |
| `Fonte/Expressao.c` | alterado | 5 |
| `Fonte/Expressao.h` | alterado | 5 |
| `Fonte/misc.c` | alterado | correção MSYS2, 4 |
| `Fonte/misc.h` | alterado | correção MSYS2 |
| `Fonte/database.c` | alterado | correção MSYS2 |
| `Fonte/macros.h` | alterado | 3 |
| `.gitignore` | alterado | correção MSYS2 |

O `Makefile` não precisou mudar, porque compila todos os `*.c` da pasta `Fonte/` e por isso já inclui o `data.c`.

---

## 6. Testes realizados

Todos os testes foram feitos no terminal do MSYS2, compilando com `make`. A compilação não gera avisos novos; os 4 avisos `-Wchar-subscripts` de `sqlcommands.c` já existiam antes.

| Etapa | Teste | Resultado |
|---|---|---|
| 1 | `create table` com `date` e `DATE`; `\d` mostra `date`; `datee` dá erro de sintaxe; a tabela continua existindo depois de reiniciar | ok |
| 2 | Programa de teste separado com 26 casos: datas válidas, anos bissextos (2000, 2024), inválidas (`2023-02-29`, `1900-02-29`, `2024-04-31`, mês 13, dia 0, ano 0, ano com 2 dígitos, `15/03/2024`, sobra no fim, aspa sem fechar, `abc`, vazio) e ida e volta texto → int → texto | 26/26 |
| 3 | INSERT com e sem lista de colunas; `'2000-2-29'` padronizado; data omitida → NULL; datas inválidas e número recusados; PK de data repetida (`'2024-3-5'` x `'2024-03-05'`) detectada; bytes conferidos no arquivo `.dat` com `od` (ex.: `e3 56 31 01` = 20010723 em *little-endian*) | ok |
| 4 | `select *`, projeção de colunas, WHERE em outra coluna, NULL, datas extremas (`0001-01-01`, `9999-12-31`) e `drawline` em `make debug` | ok |
| 5 | `=`, `!=`, `<`, `>`, `<=`, `>=`, literal à esquerda, AND, OR e parênteses; NULL fora de todas as comparações; data inválida, número e conta recusados; consultas antigas (int, double, varchar) com o mesmo resultado; DELETE e UPDATE com data no WHERE | ok |
| 6 | UPDATE de data (inclusive de NULL para data, e junto com outra coluna); data inválida e número recusados; persistência depois de reiniciar; FK de data válida e inválida, com e sem índice B+; FK date ↔ int recusada no CREATE TABLE; UPDATE em PK/FK continua proibido | ok |

Sequência para reproduzir o teste principal:

```sql
create table pessoa (id int primary key, nome varchar(20), nascimento date);
insert into pessoa values (1, 'Ana', '2001-07-23');
insert into pessoa (id, nome, nascimento) values (2, 'Bruno', '1999-12-31');
insert into pessoa values (3, 'Carla', '2000-2-29');
insert into pessoa (id, nome) values (4, 'Davi');
insert into pessoa values (5, 'Erro', '2023-02-29');      -- ERROR: invalid date
select * from pessoa;
select nome, nascimento from pessoa where nascimento >= '2000-01-01' and nascimento < '2001-01-01';
update pessoa set nascimento = '1995-06-15' where id = 4;
create table agenda (dia date primary key, descricao varchar(20));
insert into agenda values ('2024-03-05', 'prova');
insert into agenda values ('2024-3-5', 'repetida');       -- ERROR: duplicated key
create table evento (id int primary key, dia date references agenda(dia));
insert into evento values (1, '2024-03-05');
insert into evento values (2, '2024-03-07');               -- ERROR: invalid reference
```

---

## 7. Limitações e observações

**Limitações da implementação:**
- Não há funções de data, como `CURRENT_DATE`, nem conta com datas, como "data + 1 dia". Uma conta com data dá erro.
- Não é possível fazer `UPDATE ... SET nascimento = NULL`. Isso vale para todos os tipos, porque o UPDATE do UFFSDB não aceita NULL.
- Só são aceitos anos de 1 a 9999 e o formato `AAAA-MM-DD`.

**Problemas antigos que encontramos e não corrigimos, por estarem fora do escopo:**
- `dictionary.c` (`insereValor`): a variável `nTam` continua sem valor para o tipo double (`'D'`). Para date isso foi corrigido.
- `sqlcommands.c` (`afterTrigger`): o laço `for (Nodo *aux; aux; ...)` usa `aux` sem valor inicial. Isso afeta a verificação que impede um DELETE de apagar uma linha referenciada por FK, para todos os tipos.
- `README.md`: diz que no Windows o projeto só roda pelo WSL. Com a correção da seção 3, ele também roda pelo MSYS2.
