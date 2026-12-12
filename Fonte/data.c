#include <stdio.h>
#include <string.h>

#include "data.h"

/* ----------------------------------------------------------------------------------------------
    Objetivo:   Verifica se o ano é bissexto (calendário gregoriano).
                É bissexto se for divisível por 4, exceto os divisíveis por 100,
                mas os divisíveis por 400 voltam a ser bissextos (ex.: 2000 é, 1900 não é).
    Parametros: Ano.
    Retorno:    INT (1 - bissexto, 0 - não bissexto)
   ---------------------------------------------------------------------------------------------*/
int ehAnoBissexto(int ano)
{
    return (ano % 4 == 0 && ano % 100 != 0) || (ano % 400 == 0);
}

/* ----------------------------------------------------------------------------------------------
    Objetivo:   Informa quantos dias tem um mês.
    Parametros: Mês (1 a 12) e ano (para saber se fevereiro tem 28 ou 29 dias).
    Retorno:    INT (28, 29, 30, 31 ou 0 se o mês for inválido)
   ---------------------------------------------------------------------------------------------*/
int diasNoMes(int mes, int ano)
{
    //                 jan fev mar abr mai jun jul ago set out nov dez
    int dias[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    if (mes < 1 || mes > 12)
        return 0;

    if (mes == 2 && ehAnoBissexto(ano))
        return 29;

    return dias[mes - 1];
}

/* ----------------------------------------------------------------------------------------------
    Objetivo:   Verifica se a data existe no calendário.
    Parametros: Ano, mês e dia.
    Retorno:    INT (1 - válida, 0 - inválida)
   ---------------------------------------------------------------------------------------------*/
int dataValida(int ano, int mes, int dia)
{
    if (ano < DATA_ANO_MIN || ano > DATA_ANO_MAX)
        return 0;

    if (mes < 1 || mes > 12)
        return 0;

    if (dia < 1 || dia > diasNoMes(mes, ano))
        return 0;

    return 1;
}

/* ----------------------------------------------------------------------------------------------
    Objetivo:   Lê de 'min' até 'max' dígitos a partir de *p e avança o ponteiro.
                Função auxiliar usada só dentro deste arquivo (por isso é static).
    Parametros: Ponteiro para a posição atual do texto, quantidade mínima e máxima de dígitos
                e onde guardar o número lido.
    Retorno:    INT (1 - leu certo, 0 - quantidade de dígitos fora do esperado)
   ---------------------------------------------------------------------------------------------*/
static int leNumero(const char **p, int min, int max, int *valor)
{
    int qtd = 0;
    *valor = 0;

    while (**p >= '0' && **p <= '9')
    {
        if (qtd == max)
            return 0; // dígitos demais (ex.: mês "123")

        *valor = *valor * 10 + (**p - '0');
        (*p)++;
        qtd++;
    }

    return qtd >= min;
}

/* ----------------------------------------------------------------------------------------------
    Objetivo:   Converte o texto 'AAAA-MM-DD' para o inteiro AAAAMMDD, validando a data.
                As aspas simples são opcionais porque no WHERE o valor chega com aspas
                ("'2024-03-15'") e no INSERT o parser já tira as aspas ("2024-03-15").
    Parametros: Texto com a data e ponteiro onde o resultado será guardado.
    Retorno:    INT (1 - data válida, 0 - formato errado ou data inexistente)
   ---------------------------------------------------------------------------------------------*/
int textoParaData(const char *texto, int *data)
{
    int ano, mes, dia;
    int temAspas = 0;
    const char *p = texto;

    if (texto == NULL)
        return 0;

    if (*p == '\'')
    {
        temAspas = 1;
        p++;
    }

    // AAAA
    if (!leNumero(&p, 4, 4, &ano))
        return 0;
    if (*p != '-')
        return 0;
    p++;

    // MM
    if (!leNumero(&p, 1, 2, &mes))
        return 0;
    if (*p != '-')
        return 0;
    p++;

    // DD
    if (!leNumero(&p, 1, 2, &dia))
        return 0;

    // se abriu aspas, tem que fechar
    if (temAspas)
    {
        if (*p != '\'')
            return 0;
        p++;
    }

    // não pode sobrar nada depois da data (ex.: '2024-03-15abc')
    if (*p != '\0')
        return 0;

    if (!dataValida(ano, mes, dia))
        return 0;

    *data = ano * 10000 + mes * 100 + dia;
    return 1;
}

/* ----------------------------------------------------------------------------------------------
    Objetivo:   Converte o inteiro AAAAMMDD para o texto "AAAA-MM-DD".
                Ex.: 20240315 -> ano = 2024, mes = 03, dia = 15
    Parametros: Data no formato AAAAMMDD e o vetor onde o texto será escrito
                (com pelo menos TAMANHO_TEXTO_DATA posições).
    Retorno:    void
   ---------------------------------------------------------------------------------------------*/
void dataParaTexto(int data, char *texto)
{
    // unsigned + % garantem ao compilador que o ano tem no máximo 4 dígitos e
    // mês/dia no máximo 2, então o texto sempre cabe em TAMANHO_TEXTO_DATA
    unsigned int valor = (unsigned int)data;
    unsigned int ano = (valor / 10000) % 10000;
    unsigned int mes = (valor / 100) % 100;
    unsigned int dia = valor % 100;

    snprintf(texto, TAMANHO_TEXTO_DATA, "%04u-%02u-%02u", ano, mes, dia);
}
