#pragma once

/* ----------------------------------------------------------------------------------------------
    Tipo DATE do UFFSDB

    No esquema da tabela o tipo DATE é identificado pela letra 'T' ('D' já é o DOUBLE).
    A data é guardada em disco como um int (4 bytes) no formato AAAAMMDD:

        '2024-03-15'  ->  20240315

    Esse formato foi escolhido porque a ordem dos números é a mesma ordem do calendário,
    então dá para comparar duas datas com <, >, = como se fossem inteiros comuns.

    O usuário escreve a data entre aspas no formato 'AAAA-MM-DD' (o mesmo do PostgreSQL).
   ---------------------------------------------------------------------------------------------*/

#define TIPO_DATA 'T'
#define TAMANHO_TEXTO_DATA 11 // "AAAA-MM-DD" + '\0'

#define DATA_ANO_MIN 1
#define DATA_ANO_MAX 9999

// Retorna 1 se o ano é bissexto, 0 se não for.
int ehAnoBissexto(int ano);

// Retorna quantos dias o mês tem naquele ano (28, 29, 30 ou 31), ou 0 se o mês for inválido.
int diasNoMes(int mes, int ano);

// Retorna 1 se a data existe no calendário, 0 se não existir.
int dataValida(int ano, int mes, int dia);

/* Converte o texto 'AAAA-MM-DD' (com ou sem aspas simples em volta) para o int AAAAMMDD.
   Mês e dia podem ter 1 ou 2 dígitos ('2024-3-5' também é aceito).
   Retorna 1 e preenche *data se o texto for uma data válida, ou 0 se não for. */
int textoParaData(const char *texto, int *data);

/* Converte o int AAAAMMDD para o texto "AAAA-MM-DD".
   'texto' precisa ter espaço para pelo menos TAMANHO_TEXTO_DATA caracteres. */
void dataParaTexto(int data, char *texto);
