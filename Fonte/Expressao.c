#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "memoryContext.h"
#include "macros.h"
#include "types.h"
#include "Expressao.h"
#include "types.h"
#include "Utility.h"
#include "sqlcommands.h"
#include "data.h"

int operador(int id){
  return (id == SINAL) || (id == ARITIMETICO);
}

char precedArit(int id){
  return (id == ABRE_PARENT) ? 0 : id;
}

void limparExpNodos(Lista *l){
  for(Nodo *k = l->prim,*j; k; k = j){
    j = k->prox;
    rmvNodoPtr(l,k);
  }
  l->prim = l->ult = NULL;
}

void limparExpNodosInf(Lista *l){
    for(Nodo *k = l->prim,*j; k; k = j){
        inf_where *kw = (inf_where *)(k->inf);
        if (kw->token != COLUNA_NULL) kw->token = NULL;
        kw = NULL;
        j = k->prox;
        rmvNodoPtr(l,k);
    }
    l->prim = l->ult = NULL;
}

char buscaTipoObjecto(inf_where *iw,tupla *tuple){
  char tipo = iw->id;
  if(iw->id == OBJETO){
    char c = buscaColuna(tuple,(char *)iw->token)->tipoCampo;
    if (c == 'S' || c == 'C') tipo = STRING;
    else if (c == 'T') tipo = DATA;
    else tipo = VALUE_NUMBER;
  }
  return tipo;
}

/* ----------------------------------------------------------------------------------------------
    Objetivo:   Diz se dois valores podem aparecer na mesma comparacao do where.
                Data pode ser comparada com data ou com string (o literal 'AAAA-MM-DD',
                que so e convertido e validado na hora da comparacao, em relacoes).
    Retorno:    1 se sao compativeis, 0 se nao.
   ---------------------------------------------------------------------------------------------*/
static int tiposCompativeisWhere(char tipo1, char tipo2){
    if (tipo1 == tipo2) return 1;
    if ((tipo1 == DATA && tipo2 == STRING) || (tipo1 == STRING && tipo2 == DATA)) return 1;
    return 0;
}

static int ehValorWhere(char tipo){
    return tipo == STRING || tipo == VALUE_NUMBER || tipo == DATA;
}

static int ehOperadorArit(char tipo){
    return tipo == ARITIMETICO || tipo == SINAL;
}

/* ----------------------------------------------------------------------------------------------
    Objetivo:   Confere se os tipos usados em cada trecho do where (entre AND/OR) combinam.
    Retorno:    EXP_OK, EXP_TIPOS_DIFERENTES ou EXP_ERRO_DATA (data comparada com numero
                ou usada em conta aritmetica, ex: nascimento + 1).
   ---------------------------------------------------------------------------------------------*/
char validaExp(Lista *l,tupla *tuple){
    for(Nodo *i = l->prim; i; i = i->prox){
        inf_where *iw = (inf_where *)(i->inf);
        char tipo1 = buscaTipoObjecto(iw, tuple);
        if(!ehValorWhere(tipo1) && !ehOperadorArit(tipo1)) continue;
        for(Nodo *j = i->prox; j; j = j->prox){
            char tipo2 = buscaTipoObjecto((inf_where *)(j->inf),tuple);
            if(tipo2 == LOGICO) break;
            if(ehOperadorArit(tipo1) || ehOperadorArit(tipo2)){
                // conta (+ - * / %) no mesmo trecho que uma data nao faz sentido
                if(tipo1 == DATA || tipo2 == DATA) return EXP_ERRO_DATA;
                continue;
            }
            if(!ehValorWhere(tipo2) || tiposCompativeisWhere(tipo1, tipo2)) continue;
            if(tipo1 == DATA || tipo2 == DATA) return EXP_ERRO_DATA;
            return EXP_TIPOS_DIFERENTES;
        }
    }
    return EXP_OK;
}

Lista *resArit(Lista *l,tupla *tuple){
    char valida = validaExp(l, tuple);
    if(valida == EXP_ERRO_DATA){
        printf("ERROR: a date column can only be compared with a date written as 'YYYY-MM-DD' (no arithmetic with dates).\n");
        return NULL;
    }
    if(valida != EXP_OK){
        printf("Operação entre tipos diferentes inválida.\n");
        return NULL;
    }
    Lista *op = novaLista(NULL), *novaExp = novaLista(NULL);
    for(Nodo *i = l->prim; i; i = i->prox){
        inf_where *iw = (inf_where *)(i->inf);
        if(iw->id == LOGICO || iw->id == RELACIONAL){
            aritPosfixa(op, tuple ,novaExp);
            limparExpNodos(op);
            adcNodo(novaExp,novaExp->ult, (void *)novoTokenWhere(iw->token,iw->id));
        }
        else adcNodo(op,op->ult,i->inf);
    }
    aritPosfixa(op, tuple ,novaExp);
    limparExpNodos(op);
    op = NULL;
    return novaExp;
}

void aritPosfixa(Lista *l,tupla *tuple,Lista *novaExp){
    int fechap = 0;
    Pilha *p = novaPilha();
    Lista *pos = novaLista(NULL);
    for(Nodo *i = l->prim; i; i = i->prox){
        inf_where *iw = (inf_where *)(i->inf);
        if(iw->id == STRING || iw->id == OBJETO || iw->id == VALUE_NUMBER ) adcNodo(pos,pos->ult,(void *)novoTokenWhere(iw->token,iw->id));
        else if(iw->id == ABRE_PARENT){
            push(p,i->inf);
            adcNodo(novaExp,novaExp->ult,(void *)novoTokenWhere(iw->token,iw->id));
        }
        else if(operador(iw->id)){
            while(p->tam && precedArit(iw->id) <= precedArit(((inf_where *)topo(p))->id)){
                inf_where *k = (inf_where *)pop(p);
                adcNodo(pos,pos->ult,(void *)novoTokenWhere(k->token,k->id));
            }
            push(p,i->inf);
        }
        else{//caso de entrada: ')'
            fechap++;
            while(p->tam && (iw = ((inf_where *)pop(p)))->id != ABRE_PARENT)
                adcNodo(pos,pos->ult,(void *)novoTokenWhere(iw->token,iw->id));
        }
    }
    while(p->tam){
        inf_where *iw = (inf_where *)pop(p);
        if(iw->id != ABRE_PARENT) adcNodo(pos,pos->ult, (void *)novoTokenWhere(iw->token,iw->id));
    }
    // Faria muito sentido a operação ser feita em um momento separado da aritmética pós-fixa
    inf_where *iw = opArit(pos,tuple);
    adcNodo(novaExp,novaExp->ult,(void *)novoResWhere(iw->token,iw->id));

    while(fechap--) adcNodo(novaExp,novaExp->ult,
                            (void *)novoTokenWhere(")",FECHA_PARENT));
    p = NULL;
    limparExpNodosInf(pos);
    pos = NULL;
}

inf_where *opArit(Lista *l,tupla *tuple){
  /* 
  * Esse substitui poderia ser movido um nivel acima,
  * ele ficaria antes de opArit e reduziria um parametro.
  */
  substitui(l,tuple);
  if(l->tam == 1) return (inf_where *)(l->prim->inf);
  Pilha *p = novaPilha();
  for(Nodo *i = l->prim; i; i = i->prox){
    inf_where *iw = (inf_where *)(i->inf);
    if(iw->id == NULLA) return iw;
    
    if(iw->id == VALUE_NUMBER) push(p,(void *)iw);
    else{
      inf_where *op1 = (inf_where *)pop(p);
      char *oper = (char *)(iw->token);
      if(!p->tam){
          if(oper[0] == '-') *((double *)(op1->token)) *= -1;
          push(p,(void *)op1);
          continue;
      }
      inf_where *op2 = (inf_where *)topo(p);
      if(oper[0] == '*')
        *((double *)(op2->token)) *= *((double *)(op1->token));
      else if(oper[0] == '/')
        *((double *)(op2->token)) /= *((double *)(op1->token));
      else if(oper[0] == '-')
        *((double *)(op2->token)) -= *((double *)(op1->token));
      else if(oper[0] == '+')
        *((double *)(op2->token)) += *((double *)(op1->token));
      else if(oper[0] == '%'){
        int a = (int)(*((double *)(op2->token)));
        int b = (int)(*((double *)(op1->token)));
        *((double *)(op2->token)) = a % b;
      }
    }
  }
  inf_where *iw = pop(p);
    p = NULL;
  return iw;
}

void substitui(Lista *l,tupla *tuple){
  for(Nodo *i = l->prim; i; i = i->prox){
    inf_where *iw = (inf_where *)(i->inf);
    //substituindo as colunas do where pelo seu valor na tupla
    if(iw->id == OBJETO){
      column *c = buscaColuna(tuple,(char *)(iw->token));
      iw->token = converter(c->tipoCampo,c->valorCampo);
      if(iw->token == COLUNA_NULL) iw->id = NULLA;
      else if(c->tipoCampo == 'S' || c->tipoCampo == 'C') iw->id = STRING;
      else if(c->tipoCampo == 'I' || c->tipoCampo == 'D') iw->id = VALUE_NUMBER;
      else if(c->tipoCampo == 'T') iw->id = DATA;
    }
    else if(iw->id == VALUE_NUMBER){//todo inteiro vai pra double.
      double *num = uffslloc(sizeof(double));
      *num = atof((char *)(iw->token));
      iw->token = (void *)num;
    }
  }
}

column *buscaColuna(tupla *tuple, char *str){
  for(uint i = 0; i < tuple->ncols; i++)
    if(!strcmp(tuple->column[i].nomeCampo,str)) return &tuple->column[i];

  return NULL;//nao pode chegar aqui pq a query já foi validada.
}

void *converter(char tipo,char* valor){
    if(valor == COLUNA_NULL) return COLUNA_NULL;
    if(tipo == 'S' || tipo == 'C'){
        char *str = uffslloc(sizeof(char)*strlen(valor)+3);
        str[0] = '\0'; //não retire.
        strcat(str,"'");
        strcat(str,valor);
        strcat(str,"'");
        return (void *)str;
    }
    if(tipo == 'T'){ // DATE: os 4 bytes sao o int AAAAMMDD (nao pode ler como double de 8 bytes)
        int *data = uffslloc(sizeof(int));
        *data = *(int *)valor;
        return (void *)data;
    }

    double *num = uffslloc(sizeof(double));
    if(tipo == 'I') *num = (*((int *)valor))*1.0;
    else *num = *(double *)valor;
    
    return num;
}

//daqui pra baixo relações

/* ----------------------------------------------------------------------------------------------
    Objetivo:   Pega um lado de uma comparacao com data e devolve o int AAAAMMDD.
                Se o lado ja e DATA (valor da coluna) so copia; se e STRING (o literal
                '2024-03-05' ou o texto de outra coluna) converte com textoParaData.
    Retorno:    1 se deu certo, 0 se o texto nao e uma data valida.
   ---------------------------------------------------------------------------------------------*/
static int operandoParaData(inf_where *iw, int *data){
    if(iw->id == DATA){
        *data = *(int *)(iw->token);
        return 1;
    }
    return textoParaData((char *)(iw->token), data);
}

/* ----------------------------------------------------------------------------------------------
    Objetivo:   Aplica um operador relacional sobre o resultado de uma comparacao.
    Parametros: oper = ">", ">=", "<", "<=", "=" ou "!="; cmp < 0, == 0 ou > 0
                (primeiro lado menor, igual ou maior que o segundo).
    Retorno:    1 se a relacao e verdadeira, 0 se nao.
   ---------------------------------------------------------------------------------------------*/
static char aplicaRelacional(char *oper, int cmp){
    if(!strcmp(oper,">"))  return cmp > 0;
    if(!strcmp(oper,">=")) return cmp >= 0;
    if(!strcmp(oper,"<"))  return cmp < 0;
    if(!strcmp(oper,"<=")) return cmp <= 0;
    if(!strcmp(oper,"="))  return cmp == 0;
    if(!strcmp(oper,"!=")) return cmp != 0;
    return 0;
}

/* Retorna NULL se o where tiver uma data invalida (ex: '2023-02-30'). */
Lista *relacoes(Lista *l){
    Pilha *p = novaPilha();
    Lista *r = novaLista(NULL);
    for(Nodo *i = l->prim; i; i = i->prox){
        inf_where *iw = (inf_where *)(i->inf);
        if(iw->id == ABRE_PARENT || iw->id == LOGICO)
            adcNodo(r,r->ult,(void *)novoResWhere(iw->token,iw->id));
        else if(iw->id == FECHA_PARENT){
            if(((inf_where *)(r->ult->inf))->id != ABRE_PARENT)
                adcNodo(r,r->ult,(void *)novoResWhere(iw->token,iw->id));
            else{
                inf_where *rw = (inf_where *)r->ult;
                rw->token = NULL;
                rw = NULL;
                rmvNodoPtr(r,r->ult);
            }
        }
        else if((iw->id == VALUE_NUMBER || iw->id == STRING || iw->id == NULLA || iw->id == DATA) && p->tam == 2){
            inf_where *oper = pop(p);
            inf_where *op = pop(p);
            char val = 0;
            char *oper2 = (char *)(oper->token);
            if (op->id == NULLA || iw->id == NULLA)  val = 0;
            else if(op->id == DATA || iw->id == DATA){
                // comparacao com data: os dois lados viram o int AAAAMMDD,
                // e nesse formato a ordem dos numeros e a mesma ordem das datas
                int data1, data2;
                inf_where *invalido = NULL;
                if(!operandoParaData(op, &data1)) invalido = op;
                else if(!operandoParaData(iw, &data2)) invalido = iw;
                if(invalido){
                    printf("ERROR: invalid date %s in WHERE (expected format: 'YYYY-MM-DD').\n",
                           (char *)(invalido->token));
                    return NULL;
                }
                val = aplicaRelacional(oper2, (data1 > data2) - (data1 < data2));
            }
            else if(!strcmp(oper2,">")){
                if(op->id == STRING)
                val = strcmp((char *)(op->token), (char *)(iw->token)) > 0;
                else val = (*(double *)(op->token) > *(double *)(iw->token));
            }
            else if(!strcmp(oper2,">=")){
                if(op->id == STRING)
                val = strcmp((char *)(op->token), (char *)(iw->token)) >= 0;
                else val = (*(double *)(op->token) >= *(double *)(iw->token));
            }
            else if(!strcmp(oper2,"<")){
                if(op->id == STRING)
                val = strcmp((char *)(op->token), (char *)(iw->token)) < 0;
                else val = (*(double *)(op->token) < *(double *)(iw->token));
            }
            else if(!strcmp(oper2,"<=")){
                if(op->id == STRING)
                val = strcmp((char *)(op->token), (char *)(iw->token)) <= 0;
                else val = (*(double *)(op->token) <= *(double *)(iw->token));
            }
            else if(!strcmp(oper2,"=")){
                if(op->id == STRING)
                val = !strcmp((char *)(op->token), (char *)(iw->token));
                else val = (*(double *)(op->token) == *(double *)(iw->token));
            }
            else if(!strcmp(oper2,"!=")){
                if(op->id == STRING)
                    val = strcmp((char *)(op->token), (char *)(iw->token));
                else val = (*(double *)(op->token) != *(double *)(iw->token));
            }
            adcNodo(r,r->ult,(void *)novoResWhere(&val,BOOLEANO));
        }
        else push(p,(void *)iw);
    }
    p = NULL;
    return r;
}

//daqui pra baixo operações lógicas
char precedLog(char *op){
  return (tolower(op[0]) == 'a');
}

char logPosfixa(Lista *l){
  Pilha *p = novaPilha();
  Lista *pos = novaLista(NULL);
  for(Nodo *i = l->prim; i; i = i->prox){
    inf_where *iw = (inf_where *)(i->inf);
    if(iw->id == BOOLEANO) adcNodo(pos,pos->ult,i->inf);
    else if(iw->id == ABRE_PARENT) push(p,i->inf);
    else if(iw->id == LOGICO){
      inf_where *iw2;
      while(p->tam && (iw2 = (inf_where *)topo(p))->id != ABRE_PARENT
            && precedLog(iw2->token) >= precedLog(iw->token))
        adcNodo(pos,pos->ult,pop(p));
      push(p,i->inf);
    }
    else//se iw->id == FECHA_PARENT
      while(p->tam && (iw = (inf_where *)pop(p))->id != ABRE_PARENT)
        adcNodo(pos,pos->ult,(void *)iw);
  }
    while(p->tam) adcNodo(pos,pos->ult,pop(p));
    p = NULL;
    char r = opLog(pos);
    limparExpNodos(pos);
    pos = NULL;
    return r;
}

char opLog(Lista *l){
    Pilha *p = novaPilha();
    for(Nodo *i = l->prim; i; i = i->prox){
        inf_where *iw = (inf_where *)(i->inf);
        if(iw->id == BOOLEANO) push(p,i->inf);
        else{
            inf_where *v1 = (inf_where *)pop(p);
            char *dest = (char *)((inf_where *)topo(p))->token;
            if(precedLog(iw->token)) *dest &= *((char *)(v1->token));
            else *dest |= *((char *)(v1->token));
        }
    }
    char r = *((char *)(((inf_where *)pop(p))->token ));
    p = NULL;
    return r;
}
