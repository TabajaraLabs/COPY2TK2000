/* COPY2TK2000 - gerenciador de arquivos e discos do TK2000 (TKProDOS). Tabajara Labs, dez/2026.
   Codigo proprio; as funcoes seguem as do Copy II Plus. Tudo por setas, RETURN e "esquerda = voltar". */
#include <string.h>
#define VERSAO "V1.03"
typedef unsigned char u8;
typedef unsigned int  u16;
typedef unsigned long u32;

void home(void); void poe(char c); u8 tecla0(void); u8 tecla(void); void bipe(void); void sai(void);
u16 conta(void);
void __fastcall__ pbyte(char c); void para(void); void __fastcall__ tira(u8 linha);
extern u8 pflag, perro;
u8 __fastcall__ mli(u8 cmd, void *p);

#define CH  (*(u8*)0x24)
#define CV  (*(u8*)0x25)
#define INV (*(u8*)0x32)
#define K_RET 0x8D
#define K_ESQ 0x88
#define K_DIR 0x95
#define K_CIMA 0xF0
#define K_BAIXO 0xF1

/* memoria: $0800 e $0C00 buffers do ProDOS, $1000-$1FFF dados, $9FC0 lista da pasta, $B280 nomes marcados */
#define IO1 ((void*)0x0800)
#define IO2 ((void*)0x0C00)
#define BUF ((u8*)0x1000)
#define TBUF 4096
typedef struct { u8 len; char nome[15]; u8 tipo; u16 blocos; u16 data; u8 acesso; u8 marca; u8 livre; } ent_t;
#define E ((ent_t*)0x9FC0)
#define M ((char*)0xB280)
#define MAXE 200
#define LINHAS 17
#define T_DIR 0x0F

/* ---------------------------------------------------------------- tela */
static void xy(u8 x, u8 y) { CH = x; CV = y; }
static void txt(const char *s) { while (*s) poe(*s++); }
static void brancos(u8 n) { while (n--) poe(' '); }
static void limpa(u8 a, u8 b) { INV = 0; for (; a <= b; ++a) { xy(0, a); brancos(39); } }
static void campo(const char *s, u8 n) { while (n) { if (*s) poe(*s++); else poe(' '); --n; } }
static void num(u16 v, u8 larg) {
    char b[6]; u8 i = 0;
    do { b[i++] = '0' + v % 10; v /= 10; } while (v);
    while (larg > i) { poe(' '); --larg; }
    while (i) poe(b[--i]);
}
static void hex(u8 v) { poe("0123456789ABCDEF"[v >> 4]); poe("0123456789ABCDEF"[v & 15]); }
static void titulo(const char *s) {
    home(); INV = 0x7F; poe(' '); campo(s, 24); txt("COPY2TK " VERSAO " "); INV = 0;
}
static void rodape(const char *a, const char *b) { limpa(21, 22); xy(1, 21); txt(a); xy(1, 22); txt(b); }

/* lista vertical de opcoes a partir da linha y; devolve o indice ou 255 (esquerda) */
static u8 escolhe(const char * const *op, u8 n, u8 y, u8 s) {
    u8 i, k;
    for (i = 0; i < n; ++i) { INV = i == s ? 0x7F : 0; xy(3, y + i); poe(' '); campo(op[i], 30); }
    for (;;) {
        INV = 0; xy(38, 23);
        k = tecla(); i = s;
        if (k == K_RET) return s;
        if (k == K_ESQ) return 255;
        if (k == K_CIMA) s = s ? s - 1 : n - 1;
        else if (k == K_BAIXO) { if (++s == n) s = 0; }
        else {                                       /* letra: proxima opcao com aquela inicial */
            u8 j; for (j = 0; j < n; ++j) { if (++s == n) s = 0; if (((u8)op[s][0] | 0x80) == k) break; }
        }
        if (i != s) {
            INV = 0; xy(3, y + i); poe(' '); campo(op[i], 30);
            INV = 0x7F; xy(3, y + s); poe(' '); campo(op[s], 30);
        }
    }
}

/* ---------------------------------------------------------------- impressora: com pflag ligado, poe/txt/num/hex saem no papel */
static u8 so_cr, plin;          /* so_cr = 1: a impressora avanca a linha sozinha */
static void pcrlf(void) { pbyte(13); if (!so_cr) pbyte(10); }
static void pnl(void) { pcrlf(); if (++plin == 60) { pbyte(12); plin = 0; } para(); }
static void copia_tela(void) {                      /* grafico Epson, 60 pontos por polegada */
    u8 i;
    perro = 0; pbyte(27); pbyte('3'); pbyte(24);
    for (i = 0; i < 24 && !perro; ++i) { pbyte(27); pbyte('K'); pbyte(280 - 256); pbyte(1); tira(i); pcrlf(); para(); }
    pbyte(27); pbyte('2'); pcrlf();
    if (perro) bipe();
}
u8 tecla(void) { u8 k; while ((k = tecla0()) == 0x90) copia_tela(); return k; }     /* CTRL-P em qualquer lugar */

/* ---------------------------------------------------------------- caminhos e MLI */
static char pasta[66];          /* pasta aberta no navegador; "" = lista de discos */
static char org[66], dst[66];   /* origem e destino da operacao em curso */
static u8 P1[67], P2[67];       /* os mesmos no formato do ProDOS (tamanho na frente) */
static u8 parar, todos;         /* respostas do usuario durante a operacao */
static u16 feitos, falhas;
static u8 pm[20];               /* bloco de parametros do MLI */
#define W(p, v) (*(u16*)(p) = (u16)(v))
#define R(p)    (*(u16*)(p))

static void pas(u8 *p, const char *s) { p[0] = strlen(s); memcpy(p + 1, s, p[0]); }
static u8 junta(char *c, const char *nome) {        /* c = c/nome; 0 = nao cabe (o ProDOS aceita 64) */
    u8 l = strlen(c), n = strlen(nome);
    if (l + n + 1 > 64) return 0;
    c[l] = '/'; strcpy(c + l + 1, nome); return 1;
}
static u8 g_info(const char *s) { pas(P1, s); pm[0] = 10; W(pm + 1, P1); return mli(0xC4, pm); }
/* depois de g_info: +3 acesso, +4 tipo, +5 aux, +7 armazenamento, +8 blocos, +10 data, +12 hora, +14 criacao */
static u8 abre(const char *s, void *io, u8 *ref) {
    u8 e; pas(P1, s); pm[0] = 3; W(pm + 1, P1); W(pm + 3, io); e = mli(0xC8, pm); *ref = pm[5]; return e;
}
static u16 lidos;
static u8 rw(u8 cmd, u8 ref, void *b, u16 n) {
    u8 e; pm[0] = 4; pm[1] = ref; W(pm + 2, b); W(pm + 4, n); e = mli(cmd, pm); lidos = R(pm + 6); return e;
}
static u8 fecha(u8 ref) { pm[0] = 1; pm[1] = ref; return mli(0xCC, pm); }
static u8 destroi(const char *s) { pas(P1, s); pm[0] = 1; W(pm + 1, P1); return mli(0xC1, pm); }
static u16 v_total, v_livre;
static u8 unid;                                     /* drive do disco aberto (formato do ProDOS) */
static u8 bloco(u8 cmd, u16 n) { pm[0] = 3; pm[1] = unid; W(pm + 2, BUF); W(pm + 4, n); return mli(cmd, pm); }
/* total e livres do disco em unid. Conta direto no mapa: num volume de 32 MB o GET_FILE_INFO do ProDOS leva 4 segundos */
static u8 volume_info(void) {
    u8 e, k; u16 m, n;
    v_total = v_livre = 0;
    if ((e = bloco(0x80, 2)) != 0) return e;
    m = R(BUF + 0x27); v_total = R(BUF + 0x29); k = (v_total >> 12) + ((v_total & 0xFFF) != 0);
    for (n = 0; n < k; ++n) { if ((e = bloco(0x80, m + n)) != 0) return e; v_livre += conta(); }
    return 0;
}

static const char *erro_txt(u8 e) {
    switch (e) {
    case 0x27: return "ERRO DE LEITURA OU GRAVACAO";
    case 0x28: return "NAO HA DRIVE";
    case 0x2B: return "DISCO PROTEGIDO CONTRA GRAVACAO";
    case 0x2E: return "O DISCO FOI TROCADO";
    case 0x2F: return "DRIVE SEM DISCO";
    case 0x40: return "NOME INVALIDO";
    case 0x44: case 0x46: return "NAO ENCONTRADO";
    case 0x45: return "DISCO NAO ENCONTRADO";
    case 0x47: return "JA EXISTE COM ESSE NOME";
    case 0x48: return "DISCO CHEIO";
    case 0x49: return "DIRETORIO CHEIO";
    case 0x4A: case 0x4B: return "TIPO DE ARQUIVO NAO ACEITO";
    case 0x4E: return "ESTA TRAVADO";
    case 0x50: return "ARQUIVO ABERTO";
    case 0x51: return "DIRETORIO COM DEFEITO";
    case 0x52: return "NAO E UM DISCO PRODOS";
    case 0x57: return "DOIS DISCOS COM O MESMO NOME";
    case 0x5A: return "MAPA DO DISCO COM DEFEITO";
    case 0xEF: return "ELA ESTA LIGADA E PRONTA (ON LINE)?";
    case 0xF0: return "CAMINHO LONGO DEMAIS";
    case 0xF1: return "ORIGEM E DESTINO SAO O MESMO";
    case 0xF2: return "A PASTA IRIA PARA DENTRO DELA";
    case 0xF3: return "HA UMA PASTA COM ESSE NOME";
    case 0xF4: return "HA UM ARQUIVO COM ESSE NOME";
    }
    return 0;
}
static void mostra_erro(u8 e) {
    const char *s = erro_txt(e);
    if (s) txt(s); else { txt("ERRO $"); hex(e); }
}
static void pausa(void) { rodape("APERTE UMA TECLA", ""); xy(38, 23); tecla(); }
static void aviso(const char *que, u8 e) {          /* erro fora de operacao em lote */
    limpa(14, 22); bipe(); xy(1, 15); txt(que); xy(1, 17); mostra_erro(e); pausa();
}

/* ---------------------------------------------------------------- lista da pasta */
static u8 n_ent;
static u8 cheia;                /* a pasta tem mais de MAXE itens */

#define on ((u8*)0x1800)
static void le_discos(void) {
    u8 i; ent_t *q;
    n_ent = 0; pm[0] = 2; pm[1] = 0; W(pm + 2, on); mli(0xC5, pm);
    for (i = 0; i < 16; ++i) {
        u8 *r = on + i * 16, l = r[0] & 15;
        if (!r[0]) break;
        if (!l) continue;
        q = E + n_ent; q->len = l; memcpy(q->nome, r + 1, l); unid = r[0] & 0xF0; volume_info();
        q->tipo = T_DIR; q->acesso = unid; q->blocos = v_total; q->data = v_livre; q->marca = 0; ++n_ent;
    }
}
static u8 le_pasta(u8 so_pastas) {
    u8 e, ref, i, *r; ent_t *q;
    cheia = 0;
    if (!pasta[0]) { le_discos(); return 0; }
    n_ent = 0;
    if ((e = abre(pasta, IO1, &ref)) != 0) return e;
    i = 1;                                          /* o primeiro item do primeiro bloco e o cabecalho */
    while (!(e = rw(0xCA, ref, BUF, 512))) {
        for (r = BUF + 4 + i * 39; i < 13; ++i, r += 39) {
            if (!(r[0] & 0xF0)) continue;
            if (so_pastas && r[16] != T_DIR) continue;
            if (n_ent == MAXE) { cheia = 1; break; }
            q = E + n_ent++; q->len = r[0] & 15; memcpy(q->nome, r + 1, 15);
            q->tipo = r[16]; q->blocos = R(r + 19); q->data = R(r + 33); q->acesso = r[30]; q->marca = 0;
        }
        i = 0;
    }
    fecha(ref);
    return e == 0x4C ? 0 : e;
}
static void nome_de(char *d, u8 i) { u8 l = E[i].len; memcpy(d, E[i].nome, l); d[l] = 0; }

static const u8 TIPOS[] = { 0x0F,'D','I','R', 0xFF,'S','Y','S', 0xFC,'B','A','S', 0x06,'B','I','N', 0x04,'T','X','T', 0xFD,'V','A','R',
    0xFE,'R','E','L', 0xF0,'C','M','D', 0x1A,'A','W','P', 0x1B,'A','S','P', 0x19,'A','D','B', 0 };
static void poe_tipo(u8 t) {
    const u8 *p = TIPOS;
    for (; *p; p += 4) if (*p == t) { poe(p[1]); poe(p[2]); poe(p[3]); return; }
    poe('$'); hex(t);
}
static void dois(u8 v) { poe('0' + v / 10); poe('0' + v % 10); }

static void data(u16 d) { dois(d & 31); poe('/'); dois(d >> 5 & 15); poe('/'); dois((d >> 9) % 100); }
static u8 acao, topo; static u16 sel;   /* acao = 1: a primeira linha da lista e o comando */
static const char *verbo; static u8 n_marca;

static void linha(u16 k) {
    ent_t *q; u8 i;
    INV = 0; xy(0, 3 + (u8)(k - topo));
    if (k >= n_ent + acao) { brancos(39); return; }
    if (k == sel) INV = 0x7F;
    if (acao && !k) {
        poe(' '); txt(">> "); campo(verbo, 25);
        if (n_marca || verbo[0] != '(') { poe('('); num(n_marca, 0); poe(')'); }
        while (CH < 38 && CH) poe(' ');
        INV = 0; return;
    }
    q = E + (u8)(k - acao);
    poe(q->marca ? '>' : ' ');
    if (!pasta[0]) {
        for (i = 0; i < 15; ++i) poe(i < q->len ? q->nome[i] : ' ');
        txt(" S"); poe('0' + (q->acesso >> 4 & 7)); txt(",D"); poe(q->acesso & 0x80 ? '2' : '1');
        num(q->data, 6); txt(" LIVRES ");
    } else {
        poe(q->acesso & 0x80 ? ' ' : '*');
        for (i = 0; i < 15; ++i) poe(i < q->len ? q->nome[i] : ' ');
        poe(' '); poe_tipo(q->tipo); num(q->blocos, 6); poe(' ');
        if (q->data) data(q->data); else txt("SEM DATA");
        poe(' ');
    }
    INV = 0;
}
static void lista(void) { u8 i; for (i = 0; i < LINHAS; ++i) linha(topo + i); }
static void ajusta(void) {
    if (sel < topo) topo = sel;
    else if (sel - topo >= LINHAS) topo = sel - LINHAS + 1;
}
static void cabeca(const char *t) {
    titulo(t); xy(0, 1);
    if (!pasta[0]) txt("DISCOS LIGADOS");
    else { u8 l = strlen(pasta); if (l > 38) { txt("..."); txt(pasta + l - 35); } else txt(pasta); }
}

#define VER   0                 /* catalogo: RETURN abre pasta ou mostra o arquivo */
#define MARCA 1                 /* RETURN marca; a primeira linha executa */
#define UM    2                 /* RETURN escolhe um item */
#define DEST  3                 /* so pastas; a primeira linha escolhe a pasta aberta */
#define EDITA 4                 /* RETURN num arquivo devolve 1 */
#define DISCO 5                 /* RETURN ou direita num disco devolve 1 */
static void ver(void);
static char volta[16];          /* nome em que o cursor volta; no modo DISCO, o disco escolhido */
/* navega: 1 = escolheu (itens marcados, sel - acao, ou a pasta aberta); 0 = voltou ao menu */
static u8 navega(u8 modo, const char *t, const char *v) {
    u8 k, i, e, recarrega = 1; u16 velho;
    verbo = v; volta[0] = 0; sel = topo = 0;
    for (;;) {
        if (recarrega) {
            cabeca(t); xy(1, 3); txt("LENDO...");
            e = le_pasta(modo == DEST);
            if (e) { aviso(pasta, e); pasta[0] = 0; volta[0] = 0; continue; }
            acao = pasta[0] && (modo == MARCA || modo == DEST); n_marca = 0; sel = topo = 0;
            if (volta[0]) for (i = 0; i < n_ent; ++i) if (E[i].len == strlen(volta) && !memcmp(E[i].nome, volta, E[i].len)) { sel = i + acao; break; }
            volta[0] = 0; recarrega = 0; ajusta(); lista();
            if (pasta[0]) {
                volume_info(); xy(1, 20); num(v_livre, 0); txt(" BLOCOS LIVRES DE "); num(v_total, 0);
                if (cheia) txt(" (+ITENS)");
            }
            if (modo == MARCA && pasta[0]) rodape("RETURN: MARCAR  A: TUDO  G: EXECUTAR", "DIREITA: ABRIR PASTA  ESQUERDA: VOLTAR");
            else if (modo == UM) rodape("RETURN: ESCOLHER   LETRA: PROCURAR", "DIREITA: ABRIR PASTA  ESQUERDA: VOLTAR");
            else rodape("SETAS: ANDAR   RETURN: ABRIR", "ESQUERDA: VOLTAR");
            if (!(n_ent + acao)) { xy(1, 3); txt(pasta[0] ? "PASTA VAZIA" : "NENHUM DISCO PRODOS"); }
        }
        xy(38, 23); k = tecla(); velho = sel;
        if (k == K_ESQ) {
            if (!pasta[0]) return 0;
            i = strlen(pasta); while (pasta[--i] != '/') ;
            strcpy(volta, pasta + i + 1); pasta[i] = 0; recarrega = 1; continue;
        }
        if (!(n_ent + acao)) continue;
        if (k == K_CIMA) { if (sel) --sel; }
        else if (k == K_BAIXO) { if (sel + 1 < n_ent + acao) ++sel; }
        else if (acao && (k == ('G' | 0x80) || (k == K_RET && !sel))) {
            if (modo == DEST || n_marca) return 1;
            bipe();
        }
        else if (k == K_DIR || k == K_RET) {
            i = sel - acao;
            if (acao && !sel) continue;
            if (modo == DISCO) { unid = E[i].acesso; nome_de(volta, i); v_total = E[i].blocos; return 1; }
            if (k == K_RET && pasta[0] && modo == MARCA) {
                E[i].marca ^= 1; if (E[i].marca) ++n_marca; else --n_marca;
                if (sel + 1 < n_ent + acao) ++sel; else linha(sel);
                if (!topo) linha(0);
                if (sel == velho) continue;
            }
            else if (k == K_RET && modo == UM && (pasta[0] || v)) return 1;     /* v != 0: aceita escolher um disco */
            else if (!pasta[0] || E[i].tipo == T_DIR) {
                static char n[16]; nome_de(n, i);
                if (!pasta[0]) unid = E[i].acesso;
                if (!junta(pasta, n)) { bipe(); continue; }
                recarrega = 1; continue;
            }
            else if (modo == EDITA && k == K_RET) return 1;
            else if (modo == VER && k == K_RET) {
                nome_de(volta, i); strcpy(org, pasta);
                if (junta(org, volta)) ver();
                recarrega = 1; continue;
            }
            else { bipe(); continue; }
        }
        else if (k == ('A' | 0x80) && modo == MARCA && pasta[0]) {
            e = n_marca != n_ent;
            for (i = 0; i < n_ent; ++i) E[i].marca = e;
            n_marca = e ? n_ent : 0; lista(); continue;
        }
        else if (k > 0xC0 && k <= 0xDA && modo != MARCA) {
            k &= 0x7F;
            for (i = 0; i < n_ent; ++i) { if (++sel >= n_ent + acao) sel = acao; if (E[(u8)(sel - acao)].nome[0] == k) break; }
        }
        if (sel != velho) {
            i = topo; ajusta();
            if (i != topo) lista(); else { linha(velho); linha(sel); }
        }
    }
}
static u8 n_lote;
static void guarda_marcados(void) {                 /* a lista vai ser reusada para escolher o destino */
    u8 i; n_lote = 0;
    for (i = 0; i < n_ent; ++i) if (E[i].marca) nome_de(M + 16 * n_lote++, i);
}

/* ---------------------------------------------------------------- digitar um nome */
static u8 le_nome(const char *pergunta, char *b) {  /* b traz o nome sugerido; 0 = desistiu */
    u8 k, l = strlen(b);
    limpa(14, 22); xy(1, 15); txt(pergunta);
    rodape("RETURN: CONFIRMAR   ESQUERDA: APAGAR", "SEM NOME + RETURN: DESISTIR");
    for (;;) {
        INV = 0; xy(1, 17); txt("> "); b[l] = 0; txt(b); INV = 0x7F; poe(' '); INV = 0; brancos(16 - l);
        xy(38, 23); k = tecla();
        if (k == K_RET) return l;
        if (k == K_ESQ) { if (l) --l; continue; }
        k &= 0x7F; if (k >= 'a' && k <= 'z') k -= 32;
        if (l < 15 && ((k >= 'A' && k <= 'Z') || (l && ((k >= '0' && k <= '9') || k == '.')))) b[l++] = k; else bipe();
    }
}

/* ---------------------------------------------------------------- operacoes em lote */
static const char * const SEGUE[] = { "CONTINUAR", "PARAR" };
static void mostra_item(const char *v, const char *c) {
    u8 l = strlen(c);
    limpa(5, 6); xy(1, 5); txt(v); xy(1, 6); if (l > 37) { txt("..."); c += l - 34; } txt(c);
}
static void falhou(const char *c, u8 e) {
    ++falhas; bipe(); mostra_item("NAO DEU CERTO:", c); limpa(8, 22); xy(1, 8); mostra_erro(e);
    if (escolhe(SEGUE, 2, 11, 0)) parar = 1;
    limpa(8, 13);
}
/* nome do item de ordem n da pasta s, em r; 0 = acabou. Abre e fecha a pasta a cada vez: assim ela pode mudar no meio. */
static u8 it_tipo;
static u8 item(const char *s, u16 n, char *r) {
    u8 ref, i = 1, *q, ok = 0;
    if (abre(s, IO1, &ref)) return 0;
    while (!ok && !rw(0xCA, ref, BUF, 512)) {
        for (q = BUF + 4 + i * 39; i < 13; ++i, q += 39)
            if (q[0] & 0xF0) { if (!n) { memcpy(r, q + 1, 15); r[q[0] & 15] = 0; it_tipo = q[16]; ok = 1; break; } --n; }
        i = 0;
    }
    fecha(ref); return ok;
}

static const char * const EXISTE[] = { "SUBSTITUIR", "TODOS: SUBSTITUIR SEMPRE", "PULAR ESTE", "OUTRO NOME", "PARAR" };
static u8 gi[18];               /* informacoes da origem */
static u8 cria(const char *s, u8 arm) {
    pas(P1, s); pm[0] = 7; W(pm + 1, P1); pm[3] = 0xC3; pm[4] = gi[4]; memcpy(pm + 5, gi + 5, 2); pm[7] = arm; memcpy(pm + 8, gi + 14, 4);
    return mli(0xC0, pm);
}
static u8 poe_info(const char *s) {                 /* acesso, tipo, aux e data iguais aos de gi */
    pas(P1, s); memcpy(pm, gi, 14); pm[0] = 7; W(pm + 1, P1); pm[7] = 0; return mli(0xC3, pm);
}
static void copia_arq(void) {
    u8 e, r1, r2, k; u16 livres; static char n[16];
    for (;;) {
        if (!strcmp(org, dst)) { falhou(org, 0xF1); return; }
        e = g_info(dst);
        if (e == 0x46) { k = 0; break; }
        if (e) { falhou(dst, e); return; }
        if (pm[4] == T_DIR) { falhou(dst, 0xF3); return; }
        k = 1; livres = R(pm + 8);
        if (todos) break;
        bipe(); mostra_item("JA EXISTE NO DESTINO:", dst); limpa(8, 22);
        e = escolhe(EXISTE, 5, 9, 0); limpa(8, 14);
        if (e == 1) todos = 1;
        if (e < 2) break;
        if (e == 2) return;
        if (e != 3) { parar = 1; return; }
        e = strlen(dst); while (dst[--e] != '/') ;
        strcpy(n, dst + e + 1);
        if (!le_nome("NOVO NOME:", n)) return;
        limpa(14, 22); dst[e] = 0; if (!junta(dst, n)) { falhou(n, 0xF0); return; }
    }
    /* confere o espaco ANTES de apagar o arquivo antigo */
    if (!k) livres = 0;
    if (R(gi + 8) > v_livre + livres) { falhou(dst, 0x48); return; }
    if (k && (e = destroi(dst)) != 0) { falhou(dst, e); return; }
    v_livre += livres;
    mostra_item("COPIANDO", org);
    if ((e = abre(org, IO1, &r1)) != 0) { falhou(org, e); return; }
    if ((e = cria(dst, 1)) != 0) { fecha(r1); falhou(dst, e); return; }
    if ((e = abre(dst, IO2, &r2)) != 0) { fecha(r1); destroi(dst); falhou(dst, e); return; }
    while (!(e = rw(0xCA, r1, BUF, TBUF))) if ((e = rw(0xCB, r2, BUF, lidos)) != 0) break;
    if (e == 0x4C) e = 0;
    k = fecha(r2); if (!e) e = k;
    fecha(r1);
    if (!e) e = poe_info(dst);
    if (e) { destroi(dst); falhou(dst, e); return; }
    v_livre -= R(gi + 8); ++feitos;
}
#pragma static-locals (push, off)
static void copia(void) {                           /* org -> dst; desce nas pastas */
    u8 e, lo, ld; u16 n; char nome[16];
    if (parar) return;
    if ((e = g_info(org)) != 0) { falhou(org, e); return; }
    memcpy(gi, pm, 18);
    if (gi[4] != T_DIR) { copia_arq(); return; }
    lo = strlen(org); ld = strlen(dst);
    if (!strcmp(org, dst)) { falhou(org, 0xF1); return; }
    if (!strncmp(org, dst, lo) && dst[lo] == '/') { falhou(org, 0xF2); return; }
    e = g_info(dst);
    if (e == 0x46) { mostra_item("CRIANDO PASTA", dst); e = cria(dst, 0x0D); if (v_livre) --v_livre; }
    else if (!e && pm[4] != T_DIR) e = 0xF4;
    if (e) { falhou(dst, e); return; }
    for (n = 0; !parar && item(org, n, nome); ++n) {
        if (junta(org, nome) && junta(dst, nome)) copia(); else falhou(nome, 0xF0);
        org[lo] = 0; dst[ld] = 0;
    }
    ++feitos;
}
static u8 apaga(void) {                             /* org; 1 = apagou */
    u8 e, lo; u16 n; char nome[16];
    if (parar) return 0;
    if ((e = g_info(org)) != 0) { falhou(org, e); return 0; }
    if (pm[4] == T_DIR) {
        if (!(pm[3] & 0x80)) { falhou(org, 0x4E); return 0; }
        lo = strlen(org); n = 0;
        while (!parar && item(org, n, nome)) {
            if (!junta(org, nome)) { falhou(nome, 0xF0); ++n; }
            else if (!apaga()) ++n;                 /* o que ficou empurra a contagem */
            org[lo] = 0;
        }
        if (n || parar) return 0;
    }
    mostra_item("APAGANDO", org);
    if ((e = destroi(org)) != 0) { falhou(org, e); return 0; }
    ++feitos; return 1;
}
#pragma static-locals (pop)

static void resumo(const char *t) {
    titulo(t); xy(1, 5);
    txt(parar ? "INTERROMPIDO." : falhas ? "TERMINOU COM FALHAS." : "PRONTO.");
    xy(1, 7); txt("ITENS FEITOS: "); num(feitos, 0);
    if (falhas) { xy(1, 8); txt("COM ERRO: "); num(falhas, 0); }
    pausa();
}
static void comeca(const char *t) { titulo(t); parar = todos = 0; feitos = falhas = 0; }

/* ---------------------------------------------------------------- as funcoes do menu */
static void f_copiar(void) {
    static char de[66]; u8 i;
    if (!navega(MARCA, "COPIAR: O QUE?", "COPIAR OS MARCADOS")) return;
    guarda_marcados(); strcpy(de, pasta);
    pasta[0] = 0;                                   /* o destino comeca na lista de discos */
    if (!navega(DEST, "COPIAR: PARA ONDE?", "(COPIAR PARA ESTA PASTA)")) { strcpy(pasta, de); return; }
    comeca("COPIANDO"); volume_info();               /* daqui em diante a conta dos livres e nossa */
    for (i = 0; i < n_lote && !parar; ++i) {
        strcpy(org, de); strcpy(dst, pasta);
        if (junta(org, M + 16 * i) && junta(dst, M + 16 * i)) copia(); else falhou(M + 16 * i, 0xF0);
    }
    resumo("COPIAR");
}
static const char * const SIMNAO[] = { "NAO", "SIM, APAGAR" };
static void f_apagar(void) {
    u8 i, d = 0;
    if (!navega(MARCA, "APAGAR: O QUE?", "APAGAR OS MARCADOS")) return;
    for (i = 0; i < n_ent; ++i) if (E[i].marca && E[i].tipo == T_DIR) d = 1;
    guarda_marcados(); titulo("APAGAR"); xy(1, 4); txt("APAGAR "); num(n_lote, 0); txt(n_lote == 1 ? " ITEM DE" : " ITENS DE"); xy(1, 5); txt(pasta);
    if (d) { xy(1, 7); txt("HA PASTAS: VAI TUDO QUE TEM DENTRO."); }
    if (escolhe(SIMNAO, 2, 10, 0) != 1) return;
    comeca("APAGANDO");
    for (i = 0; i < n_lote && !parar; ++i) {
        strcpy(org, pasta); if (junta(org, M + 16 * i)) apaga(); else falhou(M + 16 * i, 0xF0);
    }
    resumo("APAGAR");
}
static void f_renomear(void) {
    static char n[16]; u8 e, i;
    while (navega(UM, "RENOMEAR: QUAL?", "D")) {
        i = sel - acao; nome_de(n, i); strcpy(org, pasta); strcpy(dst, pasta);
        if (!junta(org, n)) { aviso(n, 0xF0); continue; }
        if (!le_nome(pasta[0] ? "NOVO NOME:" : "NOVO NOME DO DISCO:", n)) continue;
        if (!junta(dst, n)) { aviso(n, 0xF0); continue; }
        if (!strcmp(org, dst)) continue;
        pas(P1, org); pas(P2, dst); pm[0] = 2; W(pm + 1, P1); W(pm + 3, P2);
        if ((e = mli(0xC2, pm)) != 0) aviso(org, e);
    }
}
static const char * const TRAVA[] = { "TRAVAR", "DESTRAVAR" };
static void f_travar(void) {
    u8 i, e, d;
    if (!navega(MARCA, "TRAVAR/DESTRAVAR: O QUE?", "TRAVAR OU DESTRAVAR")) return;
    guarda_marcados(); titulo("TRAVAR/DESTRAVAR");
    d = escolhe(TRAVA, 2, 6, 0); if (d == 255) return;
    comeca(TRAVA[d]);
    for (i = 0; i < n_lote && !parar; ++i) {
        strcpy(org, pasta); if (!junta(org, M + 16 * i)) { falhou(M + 16 * i, 0xF0); continue; }
        if (!(e = g_info(org))) {
            memcpy(gi, pm, 18);
            if (d) gi[3] |= 0xC3; else gi[3] &= (u8)~0xC2;  /* bits: apagar, renomear, gravar */
            e = poe_info(org);
        }
        if (e) falhou(org, e); else ++feitos;
    }
    resumo("TRAVAR/DESTRAVAR");
}
static void f_pasta(void) {
    static char n[16]; u8 e;
    while (navega(DEST, "CRIAR PASTA: ONDE?", "(CRIAR AQUI)")) {
        n[0] = 0; if (!le_nome("NOME DA PASTA:", n)) continue;
        strcpy(dst, pasta); if (!junta(dst, n)) { aviso(n, 0xF0); continue; }
        memset(gi, 0, 18); gi[4] = T_DIR; memcpy(gi + 14, (void*)0xBF90, 4);
        if ((e = cria(dst, 0x0D)) != 0) aviso(dst, e);
    }
}

/* ---------------------------------------------------------------- ver um arquivo: texto ou hexadecimal */
#define MAXP 250
#define PAG ((u32*)0x1800)      /* inicio de cada pagina de texto */
static u32 pos, fim;
static u8 marca_pos(u8 ref) { pm[0] = 2; pm[1] = ref; memcpy(pm + 2, &pos, 3); return mli(0xCE, pm); }
static void ver(void) {
    u8 ref, e, k, x, y, h, c; u16 i, p = 0, n;
    if ((e = g_info(org)) != 0 || (h = pm[4] != 0x04, e = abre(org, IO1, &ref)) != 0) { aviso(org, e); return; }
    pm[0] = 2; pm[1] = ref; pm[4] = 0; pm[5] = 0; mli(0xD1, pm); fim = 0; memcpy(&fim, pm + 2, 3);
    pos = 0; PAG[0] = 0;
    for (;;) {
        titulo(h ? "HEXADECIMAL" : "TEXTO"); xy(0, 1); campo(org + (strlen(org) > 38 ? strlen(org) - 38 : 0), 38);
        n = 0;
        if (pos < fim) { if ((e = marca_pos(ref)) != 0 || (e = rw(0xCA, ref, BUF, 1024)) != 0) { fecha(ref); aviso(org, e); return; } n = lidos; }
        i = 0;
        if (h) {
            for (y = 3; y < 19 && i < n; ++y) {
                xy(0, y); hex((u8)((pos + i) >> 16)); hex((u8)((pos + i) >> 8)); hex((u8)(pos + i)); poe(' ');
                for (x = 0; x < 8; ++x) if (i + x < n) hex(BUF[i + x]); else brancos(2);
                poe(' ');
                for (x = 0; x < 8 && i + x < n; ++x) poe(BUF[i + x]);
                i += 8;
            }
            if (i > n) i = n;
        } else {
            x = 0; y = 3; xy(0, 3);
            while (i < n) {
                c = BUF[i] & 0x7F;
                if (c == 13) { ++i; x = 0; if (++y == 20) break; xy(0, y); continue; }
                if (x == 39) { x = 0; if (++y == 20) break; xy(0, y); }
                if (c >= 32) { poe(c); ++x; }
                ++i;
            }
        }
        e = pos + i >= fim;
        rodape(e ? "FIM DO ARQUIVO   CIMA: VOLTAR" : "BAIXO: AVANCAR   CIMA: VOLTAR", h ? "DIREITA: VER TEXTO  ESQUERDA: SAIR" : "DIREITA: VER HEXA   ESQUERDA: SAIR");
        for (;;) {
            xy(38, 23); k = tecla();
            if (k == K_ESQ) { fecha(ref); return; }
            if (k == K_DIR) { h ^= 1; p = 0; pos = 0; break; }
            if ((k == K_BAIXO || k == K_RET || k == 0xA0) && !e) { pos += i; if (p < MAXP - 1) PAG[++p] = pos; break; }
            if (k == K_CIMA && p) { pos = PAG[--p]; break; }
            bipe();
        }
    }
}

/* ---------------------------------------------------------------- editor hexadecimal (arquivo ou blocos do disco) */
#define PTAM 128                /* bytes por tela: 16 linhas de 8 */
static u8 ed_arq, ed_ref, ed_mud, ed_ro;
static u16 ed_n, ed_ult, ed_len, ed_c;  /* bloco, ultimo bloco, bytes validos no bloco, cursor */
static char ed_nome[40];

static u8 digito(u8 k) {                            /* tecla -> 0..15; 255 = nao e digito */
    k &= 0x7F;
    if (k >= '0' && k <= '9') return k - '0';
    k &= 0x5F;
    if (k >= 'A' && k <= 'F') return k - 'A' + 10;
    return 255;
}
/* escolhe um numero girando os digitos: cima/baixo muda, direita/esquerda anda. 0 = desistiu (esquerda no 1o digito) */
static u8 gira(u16 *v, u8 base, u8 nd, u16 max, u8 x, u8 y, u8 p) {
    static u8 d[5]; u8 i, k, t; u16 a = *v, r;
    for (i = nd; i; ) { d[--i] = a % base; a /= base; }
    for (;;) {
        xy(x, y);
        for (i = 0; i < nd; ++i) { INV = i == p ? 0x7F : 0; poe("0123456789ABCDEF"[d[i]]); }
        INV = 0; xy(38, 23); k = tecla(); t = digito(k);
        if (k == K_CIMA) d[p] = d[p] + 1 == base ? 0 : d[p] + 1;
        else if (k == K_BAIXO) d[p] = d[p] ? d[p] - 1 : base - 1;
        else if (k == K_DIR) { if (p + 1 < nd) ++p; }
        else if (k == K_ESQ) { if (!p) return 0; --p; }
        else if (k == K_RET) {
            for (r = 0, i = 0; i < nd; ++i) {
                if (d[i] > max || r > (max - d[i]) / base) { r = max; break; }
                r = r * base + d[i];
            }
            *v = r;
            return 1;
        }
        else if (t < base) { d[p] = t; if (p + 1 < nd) ++p; }
        else bipe();
    }
}
static void ed_status(void) {
    u8 b = BUF[ed_c], c = b & 0x7F;
    limpa(19, 19); xy(1, 19); txt("BYTE $"); hex(ed_c >> 8); hex((u8)ed_c); txt(" = $"); hex(b); txt("  "); num(b, 0);
    if (c >= 32) { txt("  \""); poe(c); poe('"'); }
    if (ed_mud) { xy(29, 19); INV = 0x7F; txt("ALTERADO"); INV = 0; }
    else if (ed_ro) { xy(29, 19); txt("SO LEITURA"); }
}
static void ed_cel(u16 i, u8 cur) {                 /* um byte: hexa e letra */
    u8 y = 3 + ((u8)(i & (PTAM - 1)) >> 3), x = (u8)i & 7;
    INV = cur ? 0x7F : 0;
    xy(7 + 3 * x, y); if (i < ed_len) hex(BUF[i]); else brancos(2);
    xy(31 + x, y); poe(i < ed_len ? BUF[i] : ' ');
    INV = 0;
}
static void ed_barra(u8 cur) {
    xy(0, 2); INV = cur ? 0x7F : 0; txt(" >> OPCOES "); INV = 0; brancos(27);
    if (cur) rodape("RETURN: OPCOES (GRAVAR, IR, SAIR)", "< > BLOCO ANT./SEGUINTE  BAIXO: VOLTA");
    else rodape("SETAS: ANDAR   RETURN: MUDAR O BYTE", "SUBA ATE >> OPCOES PARA GRAVAR OU SAIR");
}
static void ed_tela(u8 barra) {                     /* a pagina de 128 bytes onde esta o cursor */
    u16 i, base = ed_c & ~(PTAM - 1); u8 y;
    titulo(ed_arq ? "EDITAR ARQUIVO" : "EDITAR BLOCOS");
    xy(0, 1); campo(ed_nome, 25); txt("BL "); num(ed_n, 0); poe('/'); num(ed_ult, 0);
    for (y = 0; y < 16; ++y) {
        i = base + y * 8;
        if (i >= ed_len) break;
        xy(0, 3 + y);
        if (ed_arq) { hex(ed_n >> 7); i += ed_n << 9; } else hex(0);
        hex(i >> 8); hex((u8)i);
    }
    for (i = base; i < base + PTAM; ++i) ed_cel(i, !barra && i == ed_c);
    ed_barra(barra); ed_status();
}
static void ed_le(void) {
    u8 e;
    ed_mud = 0; ed_len = 512; memset(BUF, 0, 512);
    if (ed_arq) {
        pos = (u32)ed_n << 9;
        if (ed_n == ed_ult) ed_len = (u16)(fim - pos);
        if (!(e = marca_pos(ed_ref))) e = rw(0xCA, ed_ref, BUF, ed_len);
    } else e = bloco(0x80, ed_n);
    if (e) { ed_len = 0; aviso("NAO CONSEGUI LER:", e); }
    if (ed_c >= ed_len) ed_c = ed_len ? ed_len - 1 : 0;
}
static const char * const ED_CONF[] = { "NAO", "SIM, GRAVAR" };
static void ed_grava(void) {
    u8 e;
    if (!ed_mud) { bipe(); return; }
    titulo("GRAVAR"); xy(1, 4); txt("GRAVAR O BLOCO "); num(ed_n, 0); txt(ed_arq ? " DO ARQUIVO" : " DO DISCO"); xy(1, 5); txt(ed_nome);
    if (!ed_arq) { xy(1, 7); txt("BLOCO ERRADO PODE ESTRAGAR O DISCO."); }
    if (escolhe(ED_CONF, 2, 10, 0) != 1) return;
    if (ed_arq) {
        pos = (u32)ed_n << 9;
        if (!(e = marca_pos(ed_ref)) && !(e = rw(0xCB, ed_ref, BUF, ed_len))) { pm[0] = 1; pm[1] = ed_ref; e = mli(0xCD, pm); }
    } else e = bloco(0x81, ed_n);
    if (e) aviso("NAO GRAVOU:", e); else ed_mud = 0;
}
static const char * const ED_SAI[] = { "GRAVAR", "DESCARTAR AS ALTERACOES", "CONTINUAR EDITANDO" };
static u8 ed_solta(void) {                          /* antes de trocar de bloco ou sair; 0 = ficar */
    u8 r;
    if (!ed_mud) return 1;
    titulo("ATENCAO"); xy(1, 4); txt("HA ALTERACOES NAO GRAVADAS.");
    r = escolhe(ED_SAI, 3, 7, 0);
    if (r == 1) return 1;
    if (r == 0) { ed_grava(); return !ed_mud; }
    return 0;
}
static u8 ed_vai(u16 n, u16 c) {                    /* troca de bloco, cursor em c; 0 = ficou onde estava */
    if (!ed_solta()) return 0;
    ed_n = n; ed_c = c; ed_le(); return 1;
}
static const char * const ED_OP[] = { "GRAVAR", "IR PARA O BLOCO...", "DESFAZER (RELER DO DISCO)", "IMPRIMIR O BLOCO", "IMPRIMIR COPIA DA TELA", "SAIR DO EDITOR" };
static void p_ini(void); static void p_fim(void); static void p_hexa(u32 end, u16 n);
static void editor(void) {
    u8 k, r, barra = 0; u16 velho, v;
    ed_n = 0; ed_c = 0; ed_le(); ed_tela(0);
    for (;;) {
        xy(38, 23); k = tecla();
        if (barra) {
            if (k == K_BAIXO) { barra = 0; ed_barra(0); ed_cel(ed_c, 1); }
            else if (k == K_ESQ && ed_n) { ed_vai(ed_n - 1, 0); ed_tela(1); }
            else if (k == K_DIR && ed_n < ed_ult) { ed_vai(ed_n + 1, 0); ed_tela(1); }
            else if (k == K_RET) {
                titulo("OPCOES"); r = escolhe(ED_OP, 6, 6, 0);
                if (r == 0) ed_grava();
                else if (r == 1) {
                    titulo("IR PARA O BLOCO"); xy(1, 6); txt("DE 0 A "); num(ed_ult, 0);
                    rodape("CIMA/BAIXO: MUDA O DIGITO  < >: ANDA", "RETURN: IR");
                    v = ed_n; xy(1, 8); txt("BLOCO:");
                    if (gira(&v, 10, 5, ed_ult, 8, 8, 0) && v != ed_n && ed_vai(v, 0)) barra = 0;
                }
                else if (r == 2) ed_le();
                else if (r == 3) {
                    p_ini(); txt(ed_nome); txt("  BLOCO "); num(ed_n, 0); pnl(); pnl();
                    p_hexa(ed_arq ? (u32)ed_n << 9 : 0, ed_len); p_fim();
                }
                else if (r == 5 && ed_solta()) return;
                ed_tela(barra);
                if (r == 4) copia_tela();
            }
            else bipe();
            continue;
        }
        velho = ed_c;
        if (k == K_ESQ) {
            if (ed_c) --ed_c;
            else if (ed_n) { ed_vai(ed_n - 1, 511); ed_tela(0); continue; }  /* so o ultimo bloco e menor */
            else bipe();
        }
        else if (k == K_DIR) { if (ed_c + 1 < ed_len) ++ed_c; else if (ed_n < ed_ult) { ed_vai(ed_n + 1, 0); ed_tela(0); continue; } }
        else if (k == K_CIMA) {
            if (ed_c >= 8) ed_c -= 8;
            else { barra = 1; ed_cel(ed_c, 0); ed_barra(1); continue; }
        }
        else if (k == K_BAIXO) {
            if (ed_c + 8 < ed_len) ed_c += 8;
            else if (ed_n < ed_ult) { ed_vai(ed_n + 1, ed_c & 7); ed_tela(0); continue; }
        }
        else if (k == ('G' | 0x80)) { ed_grava(); ed_tela(0); continue; }
        else if ((k == K_RET || digito(k) < 16) && ed_len) {
            if (ed_ro) { bipe(); continue; }
            v = digito(k) < 16 ? digito(k) << 4 | (BUF[ed_c] & 15) : BUF[ed_c];
            rodape("CIMA/BAIXO: MUDA O DIGITO  < >: ANDA", "RETURN: ACEITA  < NO INICIO: DESISTE");
            ed_cel(ed_c, 0);
            if (gira(&v, 16, 2, 255, 7 + 3 * ((u8)ed_c & 7), 3 + ((u8)(ed_c & (PTAM - 1)) >> 3), digito(k) < 16) && (u8)v != BUF[ed_c]) { BUF[ed_c] = v; ed_mud = 1; }
            ed_cel(ed_c, 1); ed_barra(0); ed_status(); continue;
        }
        else { bipe(); continue; }
        if (ed_c == velho) continue;
        if ((ed_c ^ velho) & ~(PTAM - 1)) ed_tela(0);
        else { ed_cel(velho, 0); ed_cel(ed_c, 1); ed_status(); }
    }
}
static void nomeia(const char *s) {                 /* guarda o fim do caminho para o cabecalho */
    u8 l = strlen(s);
    strcpy(ed_nome, l > 24 ? s + l - 24 : s);
}
static void f_edita_arq(void) {
    static char n[16]; u8 e;
    while (navega(EDITA, "EDITAR: QUAL ARQUIVO?", "")) {
        nome_de(n, sel); strcpy(org, pasta);
        if (!junta(org, n)) { aviso(n, 0xF0); continue; }
        if ((e = g_info(org)) != 0) { aviso(org, e); continue; }
        ed_ro = !(pm[3] & 0x02);
        if ((e = abre(org, IO1, &ed_ref)) != 0) { aviso(org, e); continue; }
        pm[0] = 2; pm[1] = ed_ref; pm[4] = 0; pm[5] = 0; mli(0xD1, pm); fim = 0; memcpy(&fim, pm + 2, 3);
        if (!fim) { fecha(ed_ref); aviso("ARQUIVO VAZIO:", 0x4C); continue; }
        ed_arq = 1; ed_ult = (u16)((fim - 1) >> 9); nomeia(n); editor(); fecha(ed_ref);
    }
}
static void f_edita_disco(void) {
    while (navega(DISCO, "EDITAR: QUAL DISCO?", "")) {
        if (!v_total) { bipe(); continue; }
        ed_arq = 0; ed_ro = 0; ed_ult = v_total - 1; ed_nome[0] = '/'; strcpy(ed_nome + 1, volta); volta[0] = 0; editor();
        pasta[0] = 0;
    }
}

/* ---------------------------------------------------------------- imprimir */
static void p_ini(void) {
    titulo("IMPRIMINDO"); xy(1, 5); txt("IMPRIMINDO..."); rodape("SEGURE ESQUERDA: PARAR", "");
    perro = plin = 0; pflag = 0x80;
}
static void p_fim(void) {
    pbyte(12); pflag = 0;
    if (perro == 1) aviso("A IMPRESSORA NAO RESPONDE.", 0xEF);
}
static void p_hexa(u32 end, u16 n) {                /* BUF, 16 bytes por linha */
    u16 i; u8 x;
    for (i = 0; i < n && !perro; i += 16) {
        hex((u8)(end >> 16)); hex((u8)(end >> 8)); hex((u8)end); txt("  ");
        for (x = 0; x < 16; ++x) { if (i + x < n) hex(BUF[i + x]); else brancos(2); poe(' '); }
        poe(' ');
        for (x = 0; x < 16 && i + x < n; ++x) poe(BUF[i + x]);
        pnl(); end += 16;
    }
}
#pragma static-locals (push, off)
static void p_cat(u8 sub) {                         /* a pasta aberta; sub = desce nas de dentro */
    u8 e, l; u16 n; char nome[16];
    if ((e = le_pasta(0)) != 0) { mostra_erro(e); pnl(); return; }
    acao = topo = 0; sel = 0xFFFF;
    txt(pasta); pnl(); pnl();
    for (n = 0; n < n_ent && !perro; ++n) { linha(n); pnl(); }
    if (cheia) { txt("(HA MAIS ITENS)"); pnl(); }
    pnl();
    if (!sub) return;
    l = strlen(pasta);
    for (n = 0; !perro && item(pasta, n, nome); ++n)
        if (it_tipo == T_DIR && junta(pasta, nome)) { p_cat(1); pasta[l] = 0; }
}
#pragma static-locals (pop)
static void p_arq(u8 h) {
    u8 ref, e, x = 0, c; u16 i;
    nome_de(volta, sel); strcpy(org, pasta);
    if (!junta(org, volta)) return;
    if ((e = abre(org, IO1, &ref)) != 0) { aviso(org, e); return; }
    p_ini(); txt(org); pnl(); pnl(); pos = 0;
    while (!perro && !(e = rw(0xCA, ref, BUF, TBUF))) {
        if (h) { p_hexa(pos, lidos); pos += lidos; continue; }
        for (i = 0; i < lidos && !perro; ++i) {
            c = BUF[i] & 0x7F;
            if (c == 13) { pnl(); x = 0; }
            else if (c >= 32) { if (x == 80) { pnl(); x = 0; } pbyte(c); ++x; }
        }
    }
    fecha(ref); p_fim();
    if (!perro && e != 0x4C) aviso(org, e);
}
static void p_blocos(void) {
    static u16 a, b, t; u8 e = 0;
    titulo("IMPRIMIR BLOCOS"); xy(1, 4); txt("DE 0 A "); num(v_total - 1, 0);
    rodape("CIMA/BAIXO: MUDA O DIGITO  < >: ANDA", "RETURN: ACEITA  < NO INICIO: DESISTE");
    a = 0; xy(1, 7); txt("DO BLOCO:"); if (!gira(&a, 10, 5, v_total - 1, 14, 7, 0)) return;
    b = a; xy(1, 9); txt("ATE O BLOCO:"); if (!gira(&b, 10, 5, v_total - 1, 14, 9, 0)) return;
    if (a > b) { t = a; a = b; b = t; }
    p_ini();
    for (; a <= b && !perro; ++a) {
        if ((e = bloco(0x80, a)) != 0) break;
        poe('/'); txt(volta); txt("  BLOCO "); num(a, 0); pnl(); p_hexa(0, 512); pnl();
        if (a == 0xFFFF) break;
    }
    p_fim(); if (e) aviso("NAO CONSEGUI LER:", e);
}
static const char * const FIML[] = { "FIM DE LINHA: CR + LF", "FIM DE LINHA: SO CR" };
static void f_imprimir(void) {
    static const char *op[] = { "CATALOGO DE UMA PASTA", "CATALOGO COM AS SUBPASTAS", "ARQUIVO COMO TEXTO", "ARQUIVO EM HEXADECIMAL", "BLOCOS DO DISCO EM HEXA", "TESTE: COPIA DESTA TELA", 0 };
    u8 s = 0;
    for (;;) {
        titulo("IMPRIMIR"); xy(1, 3); txt("CTRL-P IMPRIME A TELA EM QUALQUER HORA");
        xy(1, 15); txt("AS LINHAS SAEM UMA SOBRE A OUTRA, OU"); xy(1, 16); txt("COM UMA EM BRANCO NO MEIO? MUDE O"); xy(1, 17); txt("FIM DE LINHA.");
        rodape("SETAS: ESCOLHER   RETURN: ABRIR", "ESQUERDA: VOLTAR");
        op[6] = FIML[so_cr]; s = escolhe(op, 7, 6, s); pasta[0] = 0;
        switch (s) {
        case 255: return;
        case 0: case 1: if (navega(DEST, "IMPRIMIR: QUAL PASTA?", "(IMPRIMIR ESTA PASTA)")) { p_ini(); p_cat(s); p_fim(); } break;
        case 2: case 3: if (navega(EDITA, "IMPRIMIR: QUAL ARQUIVO?", "")) p_arq(s - 2); break;
        case 4: if (navega(DISCO, "IMPRIMIR: QUAL DISCO?", "") && v_total) p_blocos(); break;
        case 5: copia_tela(); if (perro == 1) aviso("A IMPRESSORA NAO RESPONDE.", 0xEF); break;
        case 6: so_cr ^= 1; break;
        }
    }
}

static const char * const MENU[] = { "CATALOGO E VER ARQUIVOS", "COPIAR ARQUIVOS E PASTAS", "APAGAR", "RENOMEAR ARQUIVO OU DISCO", "TRAVAR OU DESTRAVAR", "CRIAR PASTA", "EDITAR ARQUIVO (HEXA)", "EDITAR BLOCOS DO DISCO", "IMPRIMIR", "SAIR" };
/* data e hora do ProDOS, expansao de RAM (a ROM testa na partida e guarda em $47) e impressora (bit 6 de $C010 = ocupada) */
static void estado(void) {
    pm[0] = 0; mli(0x82, pm); xy(1, 17);
    if (R(0xBF90)) { data(R(0xBF90)); txt("  "); dois(*(u8*)0xBF93); poe(':'); dois(*(u8*)0xBF92); } else txt("SEM RELOGIO");
    txt("   RAM 64K"); if (*(u8*)0x47) txt("+EXPANSAO");
    xy(1, 18); txt("IMPRESSORA "); if (*(volatile u8*)0xC010 & 0x40) txt("DES"); txt("LIGADA");
}
void main(void) {
    u8 s = 0;
    for (;;) {
        titulo("MENU PRINCIPAL"); xy(1, 3); txt("GERENCIADOR DE DISCOS DO TK2000");
        estado(); xy(1, 19); txt("TABAJARA LABS - DEZ/2026");
        rodape("SETAS: ESCOLHER   RETURN: ABRIR", "");
        s = escolhe(MENU, 10, 6, s);
        if (s == 255) { s = 9; continue; }
        pasta[0] = 0;
        switch (s) {
        case 0: navega(VER, "CATALOGO", ""); break;
        case 1: f_copiar(); break;
        case 2: f_apagar(); break;
        case 3: f_renomear(); break;
        case 4: f_travar(); break;
        case 5: f_pasta(); break;
        case 6: f_edita_arq(); break;
        case 7: f_edita_disco(); break;
        case 8: f_imprimir(); break;
        case 9: return;
        }
    }
}
