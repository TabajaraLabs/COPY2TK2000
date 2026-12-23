/* COPY2TK2000 - gerenciador de arquivos e discos do TK2000 (TKProDOS). Tabajara Labs, dez/2026.
   Codigo proprio; as funcoes seguem as do Copy II Plus. Tudo por setas, RETURN e "esquerda = voltar". */
#include <string.h>
#define VERSAO "V1.05"
typedef unsigned char u8;
typedef unsigned int  u16;
typedef unsigned long u32;

void home(void); void poe(char c); u8 tecla0(void); u8 tecla(void); void bipe(void); void sai(void);
u16 conta(void);
void __fastcall__ txt(const char *s); void __fastcall__ campo(const char *s, u8 n); void __fastcall__ num(u16 v, u8 larg); void __fastcall__ hex(u8 v);     /* desfazem a compressao dos textos */
void __fastcall__ pbyte(char c); void para(void); void __fastcall__ tira(u8 linha);
extern u8 pflag, perro;
u8 __fastcall__ trilha(u8 t); void __fastcall__ motor(u8 n); void __fastcall__ passo(u8 fase);
u8 __fastcall__ mli(u8 cmd, void *p);

#define CH  (*(u8*)0x24)
#define CV  (*(u8*)0x25)
#define INV (*(u8*)0x32)
#define K_RET 0x8D
#define K_ESQ 0x88
#define K_DIR 0x95
#define K_CIMA 0xF0
#define K_BAIXO 0xF1

/* memoria: $0800 e $0C00 buffers do ProDOS, $1000-$1FFF dados e variaveis, $AC40 lista da pasta */
#define IO1 ((void*)0x0800)
#define IO2 ((void*)0x0C00)
#define BUF ((u8*)0x1000)
#define TBUF 2048
typedef struct { u8 len; char nome[15]; u8 tipo; u16 blocos; u16 data; u8 acesso; u8 marca; u8 ord; } ent_t;
#define E ((ent_t*)0xAC40)
#define M ((u8*)0x1900)         /* lugar, na pasta, de cada item marcado */
#define MAXE 200
#define LINHAS 17
#define T_DIR 0x0F

static u8 n_lote;
/* ---------------------------------------------------------------- tela */
static void xy(u8 x, u8 y) { CH = x; CV = y; }
static void brancos(u8 n) { while (n--) poe(' '); }
static void limpa(u8 a, u8 b) { INV = 0; for (; a <= b; ++a) { xy(0, a); brancos(39); } }
static void titulo(const char *s) {
    home(); INV = 0x7F; poe(' '); campo(s, 24); txt("COPY2TK " VERSAO " "); INV = 0;
}
static void rodape(const char *a, const char *b) { limpa(21, 22); xy(1, 21); txt(a); xy(1, 22); txt(b); }

/* lista vertical de opcoes a partir da linha y; devolve o indice ou 255 (esquerda) */
static void opcao(const char *s, u8 y, u8 inv) { INV = inv; xy(3, y); poe(' '); campo(s, 30); }
static u8 escolhe(const char * const *oo, u8 n_, u8 y_, u8 s_) {
    u8 i, j, k, n = n_, y = y_, s = s_; const char * const *op = oo;
    for (i = 0; i < n; ++i) opcao(op[i], y + i, i == s ? 0x7F : 0);
    for (;;) {
        INV = 0; xy(38, 23);
        k = tecla(); i = s;
        if (k == K_RET) return s;
        if (k == K_ESQ) return 255;
        if (k == K_CIMA) s = s ? s - 1 : n - 1;
        else if (k == K_BAIXO) { if (++s == n) s = 0; }
        else {                                       /* letra: proxima opcao com aquela inicial */
            for (j = 0; j < n; ++j) { if (++s == n) s = 0; if (((u8)op[s][0] | 0x80) == k) break; }
        }
        if (i != s) {
            opcao(op[i], y + i, 0); opcao(op[s], y + s, 0x7F);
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
static char nome[16];
static void sobe(char *c) { c = strrchr(c, '/'); *c = 0; }                  /* tira a ultima parte do caminho */
static u8 g_info(const char *s) { pas(P1, s); pm[0] = 10; W(pm + 1, P1); return mli(0xC4, pm); }
/* depois de g_info: +3 acesso, +4 tipo, +5 aux, +7 armazenamento, +8 blocos, +10 data, +12 hora, +14 criacao */
static u8 abre(const char *s, void *io, u8 *ref) {
    u8 e; pas(P1, s); pm[0] = 3; W(pm + 1, P1); W(pm + 3, io); e = mli(0xC8, pm); *ref = pm[5]; return e;
}
static u16 lidos; static u8 it_tipo;
static u8 rw(u8 cmd, u8 ref, void *b, u16 n) {
    u8 e; pm[0] = 4; pm[1] = ref; W(pm + 2, b); W(pm + 4, n); e = mli(cmd, pm); lidos = R(pm + 6); return e;
}
static u8 fecha(u8 ref) { pm[0] = 1; pm[1] = ref; return mli(0xCC, pm); }
static u8 destroi(const char *s) { pas(P1, s); pm[0] = 1; W(pm + 1, P1); return mli(0xC1, pm); }
static u16 v_total, v_livre;
static u8 unid;                                     /* drive do disco aberto (formato do ProDOS) */
static u8 blo(u8 cmd, u16 n, void *b) { pm[0] = 3; pm[1] = unid; W(pm + 2, b); W(pm + 4, n); return mli(cmd, pm); }
static u8 bloco(u8 cmd, u16 n) { return blo(cmd, n, BUF); }
/* total e livres do disco em unid. Conta direto no mapa: num volume de 32 MB o GET_FILE_INFO do ProDOS leva 4 segundos */
static u8 volume_info(void) {
    u8 e, k; u16 m, n;
    v_total = v_livre = 0;
    if ((e = bloco(0x80, 2)) != 0) return e;
    m = R(BUF + 0x27); v_total = R(BUF + 0x29); k = (v_total >> 12) + ((v_total & 0xFFF) != 0);
    for (n = 0; n < k; ++n) { if ((e = bloco(0x80, m + n)) != 0) return e; v_livre += conta(); }
    return 0;
}

static const u8 ERRC[] = { 0x27, 0x28, 0x2B, 0x2E, 0x2F, 0x40, 0x44, 0x46, 0x45, 0x47, 0x48, 0x49, 0x4A, 0x4B, 0x4E, 0x50, 0x51, 0x52, 0x57, 0x5A, 0xEF, 0xE0, 0xE1, 0xE2, 0xF0, 0xF1, 0xF2, 0xF3, 0xF4, 0 };
static const char * const ERRT[] = {
    "ERRO DE LEITURA OU GRAVACAO",
    "NAO HA DRIVE",
    "DISCO PROTEGIDO CONTRA GRAVACAO",
    "O DISCO FOI TROCADO",
    "DRIVE SEM DISCO",
    "NOME INVALIDO",
    "NAO ENCONTRADO",
    "NAO ENCONTRADO",
    "DISCO NAO ENCONTRADO",
    "JA EXISTE COM ESSE NOME",
    "DISCO CHEIO",
    "DIRETORIO CHEIO",
    "TIPO DE ARQUIVO NAO ACEITO",
    "TIPO DE ARQUIVO NAO ACEITO",
    "ESTA TRAVADO",
    "ARQUIVO ABERTO",
    "DIRETORIO COM DEFEITO",
    "NAO E UM DISCO PRODOS",
    "DOIS DISCOS COM O MESMO NOME",
    "MAPA DO DISCO COM DEFEITO",
    "ELA ESTA LIGADA E PRONTA (ON LINE)?",
    "OS BLOCOS DELE JA FORAM REUSADOS",
    "PASTA GRANDE DEMAIS (MAIS DE 13 BL.)",
    "NADA PARA FAZER AQUI",
    "CAMINHO LONGO DEMAIS",
    "ORIGEM E DESTINO SAO O MESMO",
    "A PASTA IRIA PARA DENTRO DELA",
    "HA UMA PASTA COM ESSE NOME",
    "HA UM ARQUIVO COM ESSE NOME" };
static void mostra_erro(u8 e) {
    u8 i;
    for (i = 0; ERRC[i]; ++i) if (ERRC[i] == e) { txt(ERRT[i]); return; }
    txt("ERRO $"); hex(e);
}
static void pausa(void) { rodape("APERTE UMA TECLA", ""); xy(38, 23); tecla(); }
static void aviso(const char *que, u8 e) {          /* erro fora de operacao em lote */
    limpa(14, 22); bipe(); xy(1, 15); txt(que); xy(1, 17); mostra_erro(e); pausa();
}

/* ---------------------------------------------------------------- lista da pasta */
static u8 n_ent;
static ent_t *ent(u8 i) { return E + i; }
static u8 cheia;                /* a pasta tem mais de MAXE itens */

#define on ((u8*)0x1200)
static void ligados(void) { pm[0] = 2; pm[1] = 0; W(pm + 2, on); mli(0xC5, pm); }
static void le_discos(void) {
    u8 i; ent_t *q;
    n_ent = 0; ligados();
    for (i = 0; i < 16; ++i) {
        u8 *r = on + i * 16, l = r[0] & 15;
        if (!r[0]) break;
        if (!l) continue;
        q = ent(n_ent); q->len = l; memcpy(q->nome, r + 1, l); unid = r[0] & 0xF0; volume_info();
        q->tipo = T_DIR; q->acesso = unid; q->blocos = v_total; q->data = v_livre; q->marca = 0; ++n_ent;
    }
}
static u8 nome_ok(u8 c, u8 j) { return (c >= 'A' && c <= 'Z') || (j && ((c >= '0' && c <= '9') || c == '.')); }
static u16 chave;               /* primeiro bloco da pasta lida (0 = pasta nunca usada) */
static u8 le_pasta(u8 filtro) {                     /* 0 = tudo, 1 = so pastas, 2 = so apagados */
    u8 e, ref, i, l, o = 0, *r; ent_t *q;
    cheia = 0; chave = 0;
    if (!pasta[0]) { le_discos(); return 0; }
    n_ent = 0;
    if ((e = abre(pasta, IO1, &ref)) != 0) return e;
    i = 1;                                          /* o primeiro item do primeiro bloco e o cabecalho */
    while (!(e = rw(0xCA, ref, BUF, 512))) {
        for (r = BUF + 4 + i * 39; i < 13; ++i, r += 39) {
            ++o; l = r[0] & 15;
            if (r[1] && !chave) chave = R(r + 37);
            if (filtro == 2) {
                if (r[0] || !R(r + 17) || r[16] == T_DIR) continue;
                for (l = 0; l < 15 && nome_ok(r[1 + l], l); ++l) ;      /* o tamanho do nome se perdeu: vai ate onde parecer nome */
                if (!l) continue;
            }
            else if (!(r[0] & 0xF0) || (filtro && r[16] != T_DIR)) continue;
            if (n_ent == MAXE) { cheia = 1; break; }
            q = ent(n_ent++); q->len = l; q->ord = o; memcpy(q->nome, r + 1, 15);
            q->tipo = r[16]; q->blocos = R(r + 19); q->data = R(r + 33); q->acesso = r[30]; q->marca = 0;
        }
        i = 0;
    }
    fecha(ref);
    return e == 0x4C ? 0 : e;
}
static void nome_de(char *d, u8 i) { ent_t *q = ent(i); memcpy(d, q->nome, 15); d[q->len] = 0; }

static const u8 TIPOS[] = { 0x0F,'D','I','R', 0xFF,'S','Y','S', 0xFC,'B','A','S', 0x06,'B','I','N', 0x04,'T','X','T', 0xFD,'V','A','R',
    0xFE,'R','E','L', 0xF0,'C','M','D', 0x1A,'A','W','P', 0x1B,'A','S','P', 0x19,'A','D','B', 0 };
static void poe_tipo(u8 t) {
    const u8 *p = TIPOS;
    for (; *p; p += 4) if (*p == t) { poe(p[1]); poe(p[2]); poe(p[3]); return; }
    poe('$'); hex(t);
}
static void dois(u8 v) { poe('0' + v / 10); poe('0' + v % 10); }

static void data(u16 d) { dois(d & 31); poe('/'); dois(d >> 5 & 15); poe('/'); dois((d >> 9) % 100); }
static u8 acao, topo, sel, tot;   /* acao = 1: a primeira linha da lista e o comando */
static const char *verbo; static u8 n_marca;

static void linha(u8 kk) {
    ent_t *q; u8 i, k = kk;
    INV = 0; xy(0, 3 + k - topo);
    if (k >= tot) { brancos(39); return; }
    if (k == sel) INV = 0x7F;
    if (acao && !k) {
        poe(' '); txt(">> "); campo(verbo, 25);
        if (n_marca || verbo[0] != '(') { poe('('); num(n_marca, 0); poe(')'); }
        while (CH < 38 && CH) poe(' ');
        INV = 0; return;
    }
    q = ent(k - acao);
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
#define APAG  6                 /* so os arquivos apagados desta pasta; RETURN devolve 1 */
#define DISCO 5                 /* RETURN ou direita num disco devolve 1 */
static void ver(void);
static char volta[16];          /* nome em que o cursor volta; no modo DISCO, o disco escolhido */
/* navega: 1 = escolheu (itens marcados, sel - acao, ou a pasta aberta); 0 = voltou ao menu */
static u8 navega(u8 modo_, const char *t, const char *v) {
    u8 modo = modo_;
    u8 k, i, e, recarrega = 1, velho;
    verbo = v; volta[0] = 0; sel = topo = 0;
    for (;;) {
        if (recarrega) {
            cabeca(t); txt("\x01\x02\x04" "LENDO...");
            e = le_pasta(modo == DEST ? 1 : modo == APAG ? 2 : 0);
            if (e) { aviso(pasta, e); pasta[0] = 0; volta[0] = 0; continue; }
            acao = pasta[0] && (modo == MARCA || modo == DEST); n_marca = 0; sel = topo = 0; tot = n_ent + acao;
            if (volta[0]) for (i = 0; i < n_ent; ++i) { nome_de(nome, i); if (!strcmp(nome, volta)) { sel = i + acao; break; } }
            volta[0] = 0; recarrega = 0; ajusta(); lista();
            if (pasta[0]) {
                volume_info(); xy(1, 20); num(v_livre, 0); txt(" BLOCOS LIVRES DE "); num(v_total, 0);
                if (cheia) txt(" (+ITENS)");
            }
            if (modo == MARCA && pasta[0]) rodape("RETURN: MARCAR  A: TUDO  G: EXECUTAR", "DIREITA: ABRIR PASTA  ESQUERDA: VOLTAR");
            else if (modo == UM) rodape("RETURN: ESCOLHER   LETRA: PROCURAR", "DIREITA: ABRIR PASTA  ESQUERDA: VOLTAR");
            else rodape("SETAS: ANDAR   RETURN: ABRIR", "ESQUERDA: VOLTAR");
            if (!tot) { xy(1, 3); txt(pasta[0] ? "PASTA VAZIA" : "NENHUM DISCO PRODOS"); }
        }
        xy(38, 23); k = tecla(); velho = sel;
        if (k == K_ESQ) {
            if (!pasta[0] || modo == APAG) return 0;
            strcpy(volta, strrchr(pasta, '/') + 1); sobe(pasta); recarrega = 1; continue;
        }
        if (!tot) continue;
        if (k == K_CIMA) { if (sel) --sel; }
        else if (k == K_BAIXO) { if (sel + 1 < tot) ++sel; }
        else if (acao && (k == ('G' | 0x80) || (k == K_RET && !sel))) {
            if (modo == DEST || n_marca) return 1;
            bipe();
        }
        else if (k == K_DIR || k == K_RET) {
            i = sel - acao;
            if (acao && !sel) continue;
            if (modo == DISCO) { unid = ent(i)->acesso; nome_de(volta, i); v_total = ent(i)->blocos; return 1; }
            if (k == K_RET && pasta[0] && modo == MARCA) {
                ent(i)->marca ^= 1; if (ent(i)->marca) ++n_marca; else --n_marca;
                if (sel + 1 < tot) ++sel; else linha(sel);
                if (!topo) linha(0);
                if (sel == velho) continue;
            }
            else if (k == K_RET && modo == UM && (pasta[0] || v)) return 1;     /* v != 0: aceita escolher um disco */
            else if (!pasta[0] || ent(i)->tipo == T_DIR) {
                static char n[16]; nome_de(n, i);
                if (!pasta[0]) unid = ent(i)->acesso;
                if (!junta(pasta, n)) { bipe(); continue; }
                recarrega = 1; continue;
            }
            else if (modo >= EDITA && k == K_RET) return 1;
            else if (modo == VER && k == K_RET) {
                nome_de(volta, i); strcpy(org, pasta);
                if (junta(org, volta)) ver();
                recarrega = 1; continue;
            }
            else { bipe(); continue; }
        }
        else if (k == ('A' | 0x80) && modo == MARCA && pasta[0]) {
            e = n_marca != n_ent;
            for (i = 0; i < n_ent; ++i) ent(i)->marca = e;
            n_marca = e ? n_ent : 0; lista(); continue;
        }
        else if (k > 0xC0 && k <= 0xDA && modo != MARCA) {
            k &= 0x7F;
            for (i = 0; i < n_ent; ++i) { if (++sel >= tot) sel = acao; if (ent(sel - acao)->nome[0] == k) break; }
        }
        if (sel != velho) {
            i = topo; ajusta();
            if (i != topo) lista(); else { linha(velho); linha(sel); }
        }
    }
}
static void guarda_marcados(void) {                 /* a lista vai ser reusada para escolher o destino */
    u8 i; n_lote = 0;
    for (i = 0; i < n_ent; ++i) if (ent(i)->marca) M[n_lote++] = ent(i)->ord;;
}

/* ---------------------------------------------------------------- digitar um nome */
static u8 le_nome(const char *pergunta, char *b) {  /* b traz o nome sugerido; 0 = desistiu */
    u8 k, l = strlen(b);
    limpa(14, 22); xy(1, 15); txt(pergunta);
    rodape("RETURN: CONFIRMAR   ESQUERDA: APAGAR", "SEM NOME + RETURN: DESISTIR");
    for (;;) {
        INV = 0; txt("\x01\x02\x12" "> "); b[l] = 0; txt(b); INV = 0x7F; poe(' '); INV = 0; brancos(16 - l);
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
static u8 item(const char *s, u16 n, char *r, u8 vagos) {   /* vagos = 1: conta tambem os lugares vazios */
    u8 ref, i = 1, *q, ok = 0;
    if (abre(s, IO1, &ref)) return 0;
    while (!ok && !rw(0xCA, ref, BUF, 512)) {
        for (q = BUF + 4 + i * 39; i < 13; ++i, q += 39)
            if (vagos || q[0] & 0xF0) { if (!n) { memcpy(r, q + 1, 15); r[q[0] & 15] = 0; it_tipo = q[16]; ok = 1; break; } --n; }
        i = 0;
    }
    fecha(ref); return ok;
}

static u16 vez[34]; static u8 niv;                 /* em que item cada nivel de pasta esta */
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
        strcpy(n, strrchr(dst, '/') + 1);
        if (!le_nome("NOVO NOME:", n)) return;
        limpa(14, 22); sobe(dst); if (!junta(dst, n)) { falhou(n, 0xF0); return; }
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
static void copia(void) {                           /* org -> dst; desce nas pastas. So `vez` precisa sobreviver a recursao */
    u8 e;
    if (parar) return;
    if ((e = g_info(org)) != 0) { falhou(org, e); return; }
    memcpy(gi, pm, 18);
    if (gi[4] != T_DIR) { copia_arq(); return; }
    e = strlen(org);
    if (!strncmp(org, dst, e)) {
        if (!dst[e]) { falhou(org, 0xF1); return; }
        if (dst[e] == '/') { falhou(org, 0xF2); return; }
    }
    e = g_info(dst);
    if (e == 0x46) { mostra_item("CRIANDO PASTA", dst); e = cria(dst, 0x0D); if (v_livre) --v_livre; }
    else if (!e && pm[4] != T_DIR) e = 0xF4;
    if (e) { falhou(dst, e); return; }
    for (vez[++niv] = 0; !parar && item(org, vez[niv], nome, 0); ++vez[niv]) {
        if (!junta(org, nome)) { falhou(nome, 0xF0); continue; }
        if (junta(dst, nome)) { copia(); sobe(dst); } else falhou(nome, 0xF0);
        sobe(org);
    }
    --niv; ++feitos;
}
static u8 apaga(void) {                             /* org; 1 = apagou */
    u8 e;
    if (parar) return 0;
    if ((e = g_info(org)) != 0) { falhou(org, e); return 0; }
    if (pm[4] == T_DIR) {
        if (!(pm[3] & 0x80)) { falhou(org, 0x4E); return 0; }
        vez[++niv] = 0;
        while (!parar && item(org, vez[niv], nome, 0)) {
            if (!junta(org, nome)) { falhou(nome, 0xF0); ++vez[niv]; continue; }
            if (!apaga()) ++vez[niv];               /* o que ficou empurra a contagem */
            sobe(org);
        }
        e = vez[niv--] != 0;
        if (e || parar) return 0;
    }
    mostra_item("APAGANDO", org);
    if ((e = destroi(org)) != 0) { falhou(org, e); return 0; }
    ++feitos; return 1;
}
/* poe em org (e dst) o i-esimo item marcado da pasta de; 0 = nao deu */
static u8 marcado(const char *de, u8 i) {
    strcpy(org, de); strcpy(dst, pasta); niv = 0;
    if (!item(de, M[i] - 1, nome, 1)) { falhou(de, 0x46); return 0; }
    if (junta(org, nome) && junta(dst, nome)) return 1;
    falhou(nome, 0xF0); return 0;
}

static void resumo(const char *t) {
    titulo(t); xy(1, 5);
    txt(parar ? "INTERROMPIDO." : falhas ? "TERMINOU COM FALHAS." : "PRONTO.");
    txt("\x01\x02\x08" "ITENS FEITOS: "); num(feitos, 0);
    if (falhas) { txt("\x01\x02\x09" "COM ERRO: "); num(falhas, 0); }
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
        if (marcado(de, i)) copia();
    }
    resumo("COPIAR");
}
static const char * const SIMNAO[] = { "NAO", "SIM, APAGAR" };
static void f_apagar(void) {
    u8 i, d = 0;
    if (!navega(MARCA, "APAGAR: O QUE?", "APAGAR OS MARCADOS")) return;
    for (i = 0; i < n_ent; ++i) if (ent(i)->marca && ent(i)->tipo == T_DIR) d = 1;
    guarda_marcados(); titulo("APAGAR"); txt("\x01\x02\x05" "APAGAR "); num(n_lote, 0); txt(n_lote == 1 ? " ITEM DE" : " ITENS DE"); xy(1, 5); txt(pasta);
    if (d) { txt("\x01\x02\x08" "HA PASTAS: VAI TUDO QUE TEM DENTRO."); }
    if (escolhe(SIMNAO, 2, 10, 0) != 1) return;
    comeca("APAGANDO");
    for (i = 0; i < n_lote && !parar; ++i) {
        if (marcado(pasta, i)) apaga();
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
        if (!marcado(pasta, i)) continue;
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

#define MAXP 250
#define PAG ((u32*)0x1600)      /* inicio de cada pagina de texto */
static u32 pos, fim;
static u8 marca_pos(u8 ref) { pm[0] = 2; pm[1] = ref; memcpy(pm + 2, &pos, 3); return mli(0xCE, pm); }

/* ---------------------------------------------------------------- editor hexadecimal (arquivo ou blocos do disco) */
#define PTAM 128                /* bytes por tela: 16 linhas de 8 */
static u8 ed_arq, ed_ref, ed_mud, ed_ro, ed_ver;   /* ed_ver: so ver, a partir do catalogo */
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
static u8 gira(u16 *vv, u8 b_, u8 n_, u16 m_, u8 x_, u8 y_, u8 p_) {
    static u8 d[5]; u8 i, k, t, base = b_, nd = n_, x = x_, y = y_, p = p_; u16 *v = vv, max = m_, a = *v, r;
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
    limpa(19, 19); txt("\x01\x02\x14" "BYTE $"); hex(ed_c >> 8); hex((u8)ed_c); txt(" = $"); hex(b); txt("  "); num(b, 0);
    if (c >= 32) { txt("  \""); poe(c); poe('"'); }
    if (ed_mud) { xy(29, 19); INV = 0x7F; txt("ALTERADO"); INV = 0; }
    else if (ed_ro) { txt("\x01\x1e\x14" "SO LEITURA"); }
}
static void ed_cel(u16 i, u8 cur) {                 /* um byte: hexa e letra */
    u8 y = 3 + ((u8)(i & (PTAM - 1)) >> 3), x = (u8)i & 7;
    INV = cur ? 0x7F : 0;
    xy(7 + 3 * x, y); if (i < ed_len) hex(BUF[i]); else brancos(2);
    xy(31 + x, y); poe(i < ed_len ? BUF[i] : ' ');
    INV = 0;
}
static void ed_barra(u8 cur) {
    xy(0, 2); INV = cur ? 0x7F : 0; txt(ed_ver ? "            " : " >> OPCOES "); INV = 0; brancos(27);
    if (ed_ver) rodape("CIMA/BAIXO: ANDAR", "DIREITA: VER TEXTO  ESQUERDA: SAIR");
    else if (cur) rodape("RETURN: OPCOES (GRAVAR, IR, SAIR)", "< > BLOCO ANT./SEGUINTE  BAIXO: VOLTA");
    else rodape("SETAS: ANDAR   RETURN: MUDAR O BYTE", "SUBA ATE >> OPCOES PARA GRAVAR OU SAIR");
}
static void ed_tela(u8 barra) {                     /* a pagina de 128 bytes onde esta o cursor */
    u16 i, base = ed_c & ~(PTAM - 1); u8 y;
    titulo(ed_ver ? "HEXADECIMAL" : ed_arq ? "EDITAR ARQUIVO" : "EDITAR BLOCOS");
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
    titulo("GRAVAR"); txt("\x01\x02\x05" "GRAVAR O BLOCO "); num(ed_n, 0); txt(ed_arq ? " DO ARQUIVO" : " DO DISCO"); xy(1, 5); txt(ed_nome);
    if (!ed_arq) { txt("\x01\x02\x08" "BLOCO ERRADO PODE ESTRAGAR O DISCO."); }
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
    titulo("ATENCAO"); txt("\x01\x02\x05" "HA ALTERACOES NAO GRAVADAS.");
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
static u8 editor(void) {                             /* devolve a tecla que saiu do modo ver */
    u8 k, r, barra = 0, passo_ = ed_ver ? PTAM : 8; u16 velho, v;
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
                    titulo("IR PARA O BLOCO"); txt("\x01\x02\x07" "DE 0 A "); num(ed_ult, 0);
                    rodape("CIMA/BAIXO: MUDA O DIGITO  < >: ANDA", "RETURN: IR");
                    v = ed_n; txt("\x01\x02\x09" "BLOCO:");
                    if (gira(&v, 10, 5, ed_ult, 8, 8, 0) && v != ed_n && ed_vai(v, 0)) barra = 0;
                }
                else if (r == 2) ed_le();
                else if (r == 3) {
                    p_ini(); txt(ed_nome); txt("  BLOCO "); num(ed_n, 0); pnl(); pnl();
                    p_hexa(ed_arq ? (u32)ed_n << 9 : 0, ed_len); p_fim();
                }
                else if (r == 5 && ed_solta()) return 0;
                ed_tela(barra);
                if (r == 4) copia_tela();
            }
            else bipe();
            continue;
        }
        if (ed_ver && (k == K_ESQ || k == K_DIR)) return k;
        velho = ed_c;
        if (k == K_ESQ) {
            if (ed_c) --ed_c;
            else if (ed_n) { ed_vai(ed_n - 1, 511); ed_tela(0); continue; }  /* so o ultimo bloco e menor */
            else bipe();
        }
        else if (k == K_DIR) { if (ed_c + 1 < ed_len) ++ed_c; else if (ed_n < ed_ult) { ed_vai(ed_n + 1, 0); ed_tela(0); continue; } }
        else if (k == K_CIMA) {
            if (ed_c >= passo_) ed_c -= passo_;
            else if (ed_ver) { if (ed_n) { ed_vai(ed_n - 1, 512 - PTAM); ed_tela(0); } continue; }
            else { barra = 1; ed_cel(ed_c, 0); ed_barra(1); continue; }
        }
        else if (k == K_BAIXO) {
            if (ed_c + passo_ < ed_len) ed_c += passo_;
            else if (ed_n < ed_ult) { ed_vai(ed_n + 1, ed_c & 7); ed_tela(0); continue; }
        }
        else if (k == ('G' | 0x80)) { ed_grava(); ed_tela(0); continue; }
        else if ((k == K_RET || digito(k) < 16) && ed_len) {
            if (ed_ro || ed_ver) { bipe(); continue; }   /* ver e so ver (v1.05) */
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
static u8 abre_ed(void) {                           /* abre org para o editor ou para ver */
    u8 e;
    if ((e = g_info(org)) != 0) return e;
    ed_ro = !(pm[3] & 0x02); it_tipo = pm[4];
    if ((e = abre(org, IO1, &ed_ref)) != 0) return e;
    pm[0] = 2; pm[1] = ed_ref; pm[4] = 0; pm[5] = 0; mli(0xD1, pm); fim = 0; memcpy(&fim, pm + 2, 3);
    ed_arq = 1; ed_ult = (u16)((fim - 1) >> 9); nomeia(org); return 0;
}
static void f_edita_arq(void) {
    u8 e;
    while (navega(EDITA, "EDITAR: QUAL ARQUIVO?", "")) {
        nome_de(nome, sel); strcpy(org, pasta);
        if (!junta(org, nome)) e = 0xF0;
        else if (!(e = abre_ed())) { if (fim) editor(); else e = 0xE2; fecha(ed_ref); }
        if (e) aviso(org, e);
    }
}
/* ver um arquivo: texto aqui; hexadecimal no editor */
static void ver(void) {
    u8 e, k, x, y, h, c; u16 i, p = 0, n;
    if ((e = abre_ed()) != 0) { aviso(org, e); return; }
    pos = 0; PAG[0] = 0; h = it_tipo != 0x04;
    for (;;) {
        if (h) {
            h = 0;
            if (fim) { ed_ver = 1; k = editor(); ed_ver = 0; if (k == K_ESQ) break; }
            pos = 0; p = 0;
        }
        titulo("TEXTO"); xy(0, 1); txt(ed_nome); n = 0;
        if (pos < fim) { if ((e = marca_pos(ed_ref)) != 0 || (e = rw(0xCA, ed_ref, BUF, 1024)) != 0) { aviso(org, e); break; } n = lidos; }
        x = i = 0; y = 3; xy(0, 3);
        for (; i < n; ++i) {
            c = BUF[i] & 0x7F;
            if (x == 39 && c != 13) { x = 0; if (++y == 20) break; xy(0, y); }
            if (c == 13) { x = 0; if (++y == 20) { ++i; break; } xy(0, y); }
            else if (c >= 32) { poe(c); ++x; }
        }
        e = pos + i >= fim;
        rodape(e ? "FIM DO ARQUIVO   CIMA: VOLTAR" : "BAIXO: AVANCAR   CIMA: VOLTAR", "DIREITA: VER HEXA   ESQUERDA: SAIR");
        for (;;) {
            xy(38, 23); k = tecla();
            if (k == K_ESQ || k == K_DIR) { h = 1; break; }
            if ((k == K_BAIXO || k == K_RET || k == 0xA0) && !e) { pos += i; if (p < MAXP - 1) PAG[++p] = pos; break; }
            if (k == K_CIMA && p) { pos = PAG[--p]; break; }
            bipe();
        }
        if (k == K_ESQ) break;
    }
    fecha(ed_ref);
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
    titulo("IMPRIMINDO"); txt("\x01\x02\x06" "IMPRIMINDO..."); rodape("SEGURE ESQUERDA: PARAR", "");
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
static void p_cat(u8 sub) {                         /* a pasta aberta; sub = desce nas de dentro */
    u8 n, e;
    if ((e = le_pasta(0)) != 0) { mostra_erro(e); pnl(); return; }
    acao = topo = 0; tot = n_ent; sel = 255;
    txt(pasta); pnl(); pnl();
    for (n = 0; n < n_ent && !perro; ++n) { linha(n); pnl(); }
    if (cheia) { txt("(HA MAIS ITENS)"); pnl(); }
    pnl();
    if (!sub) return;
    for (vez[++niv] = 0; !perro && item(pasta, vez[niv], nome, 0); ++vez[niv])
        if (it_tipo == T_DIR && junta(pasta, nome)) { p_cat(1); sobe(pasta); }
    --niv;
}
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
    titulo("IMPRIMIR BLOCOS"); txt("\x01\x02\x05" "DE 0 A "); num(v_total - 1, 0);
    rodape("CIMA/BAIXO: MUDA O DIGITO  < >: ANDA", "RETURN: ACEITA  < NO INICIO: DESISTE");
    a = 0; txt("\x01\x02\x08" "DO BLOCO:"); if (!gira(&a, 10, 5, v_total - 1, 14, 7, 0)) return;
    b = a; txt("\x01\x02\x0a" "ATE O BLOCO:"); if (!gira(&b, 10, 5, v_total - 1, 14, 9, 0)) return;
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
        titulo("IMPRIMIR"); txt("\x01\x02\x04" "CTRL-P IMPRIME A TELA EM QUALQUER HORA");
        txt("\x01\x02\x10" "AS LINHAS SAEM UMA SOBRE A OUTRA, OU"); txt("\x01\x02\x11" "COM UMA EM BRANCO NO MEIO? MUDE O"); txt("\x01\x02\x12" "FIM DE LINHA.");
        rodape("SETAS: ESCOLHER   RETURN: ABRIR", "ESQUERDA: VOLTAR");
        op[6] = FIML[so_cr]; s = escolhe(op, 7, 6, s); pasta[0] = 0;
        switch (s) {
        case 255: return;
        case 0: case 1: if (navega(DEST, "IMPRIMIR: QUAL PASTA?", "(IMPRIMIR ESTA PASTA)")) { niv = 0; p_ini(); p_cat(s); p_fim(); } break;
        case 2: case 3: if (navega(EDITA, "IMPRIMIR: QUAL ARQUIVO?", "")) p_arq(s - 2); break;
        case 4: if (navega(DISCO, "IMPRIMIR: QUAL DISCO?", "") && v_total) p_blocos(); break;
        case 5: copia_tela(); if (perro == 1) aviso("A IMPRESSORA NAO RESPONDE.", 0xEF); break;
        case 6: so_cr ^= 1; break;
        }
    }
}

/* ---------------------------------------------------------------- o diretorio por dentro: ordenar, programa de boot, recuperar */
#define ORD  ((u8*)0x0800)      /* nenhum arquivo aberto: os buffers do ProDOS estao livres */
#define BL   ((u16*)0x0900)
#define NOM  ((char*)0x0A00)
static u8 nb, ns;               /* blocos e lugares do diretorio */
static u8 *lugar(u8 i) { return i < 123 ? (u8*)0xAC40 + 39 * i : (u8*)0x1200 + 39 * (i - 123); }
static u8 le_dir(void) {                            /* a pasta de primeiro bloco `chave` vai inteira para a memoria */
    u8 e, i; u16 b = chave;
    if (!b) return 0xE2;
    for (nb = ns = 0; b; ++nb) {
        if (nb == 13) return 0xE1;
        if ((e = bloco(0x80, b)) != 0) return e;
        BL[nb] = b;
        for (i = !nb; i < 13; ++i) { memcpy(lugar(ns), BUF + 4 + 39 * i, 39); ORD[ns] = ns; ++ns; }
        b = R(BUF + 2);
    }
    return 0;
}
static u8 grava_dir(void) {                         /* na ordem de ORD; acerta nas subpastas onde esta a entrada delas */
    u8 e, i, j, k = 0, n, *q, *p;
    for (j = 0; j < nb; ++j) {
        if ((e = bloco(0x80, BL[j])) != 0) return e;
        n = k;
        for (i = !j; i < 13; ++i) memcpy(BUF + 4 + 39 * i, lugar(ORD[k++]), 39);
        if ((e = bloco(0x81, BL[j])) != 0) return e;
        for (i = !j; i < 13; ++i) {
            q = lugar(ORD[n++]);
            if ((q[0] & 0xF0) != 0xD0) continue;
            p = BUF + 4 + 35;
            if ((e = bloco(0x80, R(q + 17))) != 0) return e;
            if (R(p) == BL[j] && p[2] == i + 1) continue;
            W(p, BL[j]); p[2] = i + 1;
            if ((e = bloco(0x81, R(q + 17))) != 0) return e;
        }
    }
    return 0;
}
static u8 eh_boot(const u8 *q) {                    /* programa que o ProDOS pode executar no boot */
    u8 l = q[0] & 15;
    return q[0] & 0xF0 && q[16] == 0xFF && l > 7 && !memcmp(q + 1 + l - 7, ".SYSTEM", 7);
}
static void primeiro(u8 p) {                        /* o lugar p da ordem passa para o comeco */
    u8 v = ORD[p];
    while (p) { ORD[p] = ORD[p - 1]; --p; }
    ORD[0] = v;
}
static u8 crit;
static u8 depois(const u8 *aa, const u8 *bb) {      /* 1 = a vem depois de b */
    const u8 *a = aa, *b = bb; u8 i, la = a[0] & 15, lb = b[0] & 15; u16 x = 0, y = 0;
    if (!(b[0] & 0xF0)) return 0;                   /* lugares vagos (e apagados) no fim */
    if (!(a[0] & 0xF0)) return 1;
    if (crit == 1) { x = a[16]; y = b[16]; }
    else if (crit == 2) { y = R(a + 33); x = R(b + 33); if (x == y) { y = R(a + 35); x = R(b + 35); } }
    else if (crit == 3) { y = R(a + 19); x = R(b + 19); }
    if (x != y) return x > y;
    for (i = 1; i <= la && i <= lb; ++i) if (a[i] != b[i]) return a[i] > b[i];
    return la > lb;
}
static void fim_dir(u8 e, const char *ok) {
    if (e) { aviso("NAO DEU CERTO:", e); return; }
    limpa(5, 22); xy(1, 8); txt(ok); pausa();
}
static const char * const CRIT[] = { "NOME", "TIPO", "DATA (MAIS NOVO PRIMEIRO)", "TAMANHO (MAIOR PRIMEIRO)" };
static void f_ordenar(void) {
    u8 e, i, j, v, b = 255;
    if (!navega(DEST, "ORDENAR: QUAL PASTA?", "(ORDENAR ESTA PASTA)")) return;
    cabeca("ORDENAR POR"); crit = escolhe(CRIT, 4, 5, 0);
    if (crit == 255) return;
    txt("\x01\x02\x0c" "ORDENANDO... NAO DESLIGUE.");
    le_pasta(1);
    if (!(e = le_dir())) {
        if (chave == 2) for (i = 0; i < ns; ++i) if (eh_boot(lugar(i))) { b = i; break; }
        for (i = 1; i < ns; ++i) {
            v = ORD[i];
            for (j = i; j && depois(lugar(ORD[j - 1]), lugar(v)); --j) ORD[j] = ORD[j - 1];
            ORD[j] = v;
        }
        if (b != 255) { for (i = 0; ORD[i] != b; ++i) ; primeiro(i); }
        e = grava_dir();
    }
    fim_dir(e, "PASTA EM ORDEM.");
}
static void f_boot(void) {
    static const char *op[12]; static u8 qual[12]; u8 e, i, n = 0;
    if (!navega(DISCO, "PROGRAMA DE BOOT: DISCO?", "")) return;
    chave = 2;
    if (!(e = le_dir())) {
        for (i = 0; i < ns && n < 12; ++i) if (eh_boot(lugar(i))) {
            op[n] = NOM + 16 * n; memcpy(NOM + 16 * n, lugar(i) + 1, 15); NOM[16 * n + (lugar(i)[0] & 15)] = 0; qual[n++] = i;
        }
        if (!n) e = 0xE2;
        else {
            titulo("PROGRAMA DE BOOT"); txt("\x01\x02\x03" "O PRIMEIRO E O ATUAL. ESCOLHA O NOVO:");
            rodape("RETURN: ESCOLHER", "ESQUERDA: VOLTAR");
            i = escolhe(op, n, 5, 0); if (i == 255) return;
            primeiro(qual[i]); e = grava_dir();
        }
    }
    fim_dir(e, "PRONTO. VALE NO PROXIMO BOOT.");
}
/* recuperar: o DESTROY zera o 1o byte da entrada, solta os blocos no mapa e troca as metades dos blocos de indice */
#define MAPA ((u8*)0x1400)
static u16 mapa0, mapan;        /* primeiro bloco do mapa e o que esta em MAPA */
static u8 usar, troc;           /* usar = 0 so confere, 1 marca como usado; troc = 1: indice com as metades trocadas */
static u8 pega(u16 b) {
    u8 e, m, *p; u16 n = mapa0 + (b >> 12);
    if (!b || b >= v_total) return 0xE0;
    if (n != mapan) { mapan = 0; if ((e = blo(0x80, n, MAPA)) != 0) return e; mapan = n; }
    p = MAPA + ((b & 0xFFF) >> 3); m = 0x80 >> ((u8)b & 7);
    if (!(*p & m)) return 0xE0;
    if (!usar) return 0;
    *p ^= m; return blo(0x81, n, MAPA);
}
static u16 aponta(const u8 *t, u8 i) { return troc ? t[i] << 8 | t[256 + i] : t[i] | t[256 + i] << 8; }
static void destroca(u8 *t) { u8 i = 0, c; if (troc) do { c = t[i]; t[i] = t[256 + i]; t[256 + i] = c; } while (++i); }
static u8 indice(u16 b, u16 n) {                    /* bloco de indice com n blocos de dados */
    u8 e, i; u16 x;
    if ((e = pega(b)) != 0 || (e = blo(0x80, b, BUF + 0x200)) != 0) return e;
    for (i = 0; n; --n, ++i) if ((x = aponta(BUF + 0x200, i)) != 0 && (e = pega(x)) != 0) return e;
    if (!usar || !troc) return 0;
    destroca(BUF + 0x200); return blo(0x81, b, BUF + 0x200);
}
static u8 topo_arq(u8 st, u16 b, u16 n) {           /* n blocos de dados a partir do bloco-chave b */
    u8 e, i; u16 x, q;
    if (st == 1) return pega(b);
    if (st == 2) return indice(b, n);
    if ((e = pega(b)) != 0 || (e = blo(0x80, b, BUF + 0x600)) != 0) return e;
    for (i = 0; n; n -= q, ++i) { q = n > 256 ? 256 : n; if ((x = aponta(BUF + 0x600, i)) != 0 && (e = indice(x, q)) != 0) return e; }
    if (!usar || !troc) return 0;
    destroca(BUF + 0x600); return blo(0x81, b, BUF + 0x600);
}
static void f_recuperar(void) {
    static char n[16]; static u8 en[39]; u8 e, i, l, st; u16 b, q;
    if (!navega(DEST, "RECUPERAR: QUAL PASTA?", "(PROCURAR NESTA PASTA)")) return;
    if (!navega(APAG, "RECUPERAR: QUAL ARQUIVO?", "")) return;
    nome_de(n, sel); i = ent(sel)->ord; b = chave;
    l = le_nome("NOME (APAGUE O QUE SOBRAR NO FIM):", n);
    if (!l) return;
    strcpy(dst, pasta);
    if (!junta(dst, n)) e = 0xF0; else if (!(e = g_info(dst))) e = 0x47;
    if (e != 0x46) { fim_dir(e, ""); return; }
    volume_info(); bloco(0x80, 2); mapa0 = R(BUF + 0x27); mapan = 0;
    while (i > 12) { bloco(0x80, b); b = R(BUF + 2); i -= 13; }
    if (!(e = bloco(0x80, b))) {
        memcpy(en, BUF + 4 + 39 * i, 39);
        fim = 0; memcpy(&fim, en + 21, 3); q = (u16)((fim + 511) >> 9);
        st = q < 2 ? 1 : q <= 256 ? 2 : 3;
        for (troc = 1; ; troc = 0) {                /* confere tudo antes de gravar qualquer coisa */
            usar = 0; e = topo_arq(st, R(en + 17), q);
            if (!e || !troc) break;
        }
        if (!e) { usar = 1; e = topo_arq(st, R(en + 17), q); }
        if (!e) {
            en[0] = st << 4 | l; memset(en + 1, 0, 15); memcpy(en + 1, n, l); en[30] |= 0xC3;
            bloco(0x80, b); memcpy(BUF + 4 + 39 * i, en, 39); e = bloco(0x81, b);
            if (!e) { bloco(0x80, chave); ++R(BUF + 4 + 33); e = bloco(0x81, chave); }
        }
    }
    fim_dir(e, "ARQUIVO RECUPERADO.");
}

/* ---------------------------------------------------------------- verificar e formatar */
static u8 verifica(void) {                          /* le todos os blocos de unid; devolve 1 se achou defeito */
    u16 b, ruim = 0; u8 e;
    limpa(5, 22); txt("\x01\x02\x06" "LENDO O BLOCO"); rodape("SEGURE ESQUERDA: PARAR", ""); perro = 0;
    for (b = 0; b < v_total; ++b) {
        if (!(b & 7)) { xy(15, 5); num(b, 5); para(); if (perro) break; }
        if ((e = bloco(0x80, b)) != 0) {
            if (ruim < 48) { xy(1 + 6 * (ruim % 6), 9 + ruim / 6); num(b, 5); }
            if (!ruim++) { txt("\x01\x02\x09" "BLOCOS RUINS:"); }
        }
    }
    perro = 0; xy(1, 18); num(b, 0); txt(" BLOCOS LIDOS, "); num(ruim, 0); txt(" COM DEFEITO."); pausa();
    return ruim != 0;
}
static const char * const SIMF[] = { "NAO", "SIM, APAGAR TUDO E FORMATAR" };
static void f_formatar(void) {
    static char n[16]; static const char *op[8]; static u8 un[8]; char *s; u8 e, i, l, t, f = 0, *r; u16 b;
    titulo("FORMATAR"); txt("\x01\x02\x04" "LENDO...");
    ligados();
    for (t = i = 0; t < 8 && on[i]; i += 16) {      /* todos os drives, inclusive com disco que nao e ProDOS */
        r = on + i; l = r[0] & 15; if (!l && r[1] == 0x28) continue;
        s = NOM + 32 * t; op[t] = s; un[t++] = r[0] & 0xF0;
        memcpy(s, "S0,D1  ?", 9); s[1] += r[0] >> 4 & 7; if (r[0] & 0x80) s[4] = '2';
        if (l) { memcpy(s + 7, r + 1, l); s[7 + l] = 0; }
    }
    if (!t) { aviso("FORMATAR:", 0x28); return; }
    limpa(3, 3); txt("\x01\x02\x04" "QUAL DRIVE? (?: SEM DISCO PRODOS)"); rodape("RETURN: ESCOLHER", "ESQUERDA: VOLTAR");
    i = escolhe(op, t, 5, 0); if (i == 255) return;
    /* o carregador do boot (blocos 0 e 1) vem de um disco que o tenha */
    for (l = 0; l < t && !f; ++l) { unid = un[l]; f = !bloco(0x80, 0) && BUF[0] == 1 && BUF[1] == 0x38 && !blo(0x80, 0, BUF + 0x400) && !blo(0x80, 1, BUF + 0x600); }
    unid = un[i]; e = volume_info(); l = (unid & 0x70) == 0x10;     /* slot 1 = Disk II */
    if (l) v_total = 280; else if (e || !v_total) { aviso("SO VOLUMES QUE JA SAO PRODOS.", e); return; }
    strcpy(n, "DISCO.NOVO"); if (!le_nome("NOME DO DISCO:", n)) return;
    titulo("FORMATAR"); txt("\x01\x02\x05" "VAI APAGAR TUDO QUE HA EM"); xy(1, 5); txt(op[i]);
    if (escolhe(SIMF, 2, 8, 0) != 1) return;
    limpa(8, 22); txt("\x01\x02\x09" "FORMATANDO..."); e = 0;
    if (l) {
        motor(unid & 0x80 ? 2 : 1);
        for (i = 80; i; --i) passo(i - 1 & 3);      /* encosta na trilha 0 */
        for (t = 0; t < 35 && !e; ++t) {
            if (t) { passo(2 * t - 1 & 3); passo(2 * t & 3); }
            txt("\x01\x10\x09" "TRILHA "); num(t, 0); e = trilha(t);
        }
        motor(0);
    }
    if (!e && f) { if (!(e = blo(0x81, 0, BUF + 0x400))) e = blo(0x81, 1, BUF + 0x600); }
    for (b = 2; b < 6 && !e; ++b) {
        memset(BUF, 0, 512); if (b > 2) BUF[0] = b - 1; if (b < 5) BUF[2] = b + 1;
        if (b == 2) {
            BUF[4] = 0xF0 | strlen(n); memcpy(BUF + 5, n, strlen(n)); memcpy(BUF + 28, (void*)0xBF90, 4);
            BUF[34] = 0xC3; BUF[35] = 39; BUF[36] = 13; BUF[39] = 6; W(BUF + 41, v_total);
        }
        e = bloco(0x81, b);
    }
    t = (v_total >> 12) + ((v_total & 0xFFF) != 0);
    for (i = 0; i < t && !e; ++i) {
        memset(BUF, 0xFF, 512);
        if (!i) for (l = 0; l < 6 + t; ++l) BUF[l >> 3] &= ~(0x80 >> (l & 7));
        if (i == t - 1 && (b = v_total & 0xFFF) != 0) { r = BUF + (b >> 3); *r &= ~(0xFF >> ((u8)b & 7)); memset(r + 1, 0, 511 - (b >> 3)); }
        e = bloco(0x81, 6 + i);
    }
    if (e) { aviso("NAO FORMATOU:", e); return; }
    titulo("FORMATADO");
    if (!f) { txt("\x01\x02\x03" "SEM CARREGADOR DE BOOT."); }
    if ((unid & 0x70) == 0x10) verifica(); else fim_dir(0, "FORMATADO.");
}
static const char * const FDISCO[] = { "ORDENAR O DIRETORIO", "ESCOLHER O PROGRAMA DE BOOT", "RECUPERAR ARQUIVO APAGADO", "VERIFICAR O DISCO", "FORMATAR" };
static void f_disco(void) {
    u8 s = 0;
    for (;;) {
        titulo("DISCO E DIRETORIO"); rodape("SETAS: ESCOLHER   RETURN: ABRIR", "ESQUERDA: VOLTAR");
        s = escolhe(FDISCO, 5, 6, s); pasta[0] = 0;
        switch (s) {
        case 255: return;
        case 0: f_ordenar(); break;
        case 1: f_boot(); break;
        case 2: f_recuperar(); break;
        case 3: if (navega(DISCO, "VERIFICAR: QUAL DISCO?", "") && v_total) { titulo("VERIFICAR"); verifica(); } break;
        case 4: f_formatar(); break;
        }
    }
}

static const char * const MENU[] = { "CATALOGO E VER ARQUIVOS", "COPIAR ARQUIVOS E PASTAS", "APAGAR", "RENOMEAR ARQUIVO OU DISCO", "TRAVAR OU DESTRAVAR", "CRIAR PASTA", "EDITAR ARQUIVO (HEXA)", "EDITAR BLOCOS DO DISCO", "IMPRIMIR", "DISCO: ORDENAR, FORMATAR...", "SAIR" };
/* data e hora do ProDOS, expansao de RAM (a ROM testa na partida e guarda em $47) e impressora (bit 6 de $C010 = ocupada) */
static void estado(void) {
    pm[0] = 0; mli(0x82, pm); xy(1, 17);
    if (R(0xBF90)) { data(R(0xBF90)); txt("  "); dois(*(u8*)0xBF93); poe(':'); dois(*(u8*)0xBF92); } else txt("SEM RELOGIO");
    txt("   RAM 64K"); if (*(u8*)0x47) txt("+EXPANSAO");
    txt("\x01\x02\x13" "IMPRESSORA "); if (*(volatile u8*)0xC010 & 0x40) txt("DES"); txt("LIGADA");
}
void main(void) {
    u8 s = 0;
    for (;;) {
        titulo("MENU PRINCIPAL"); txt("\x01\x02\x04" "GERENCIADOR DE DISCOS DO TK2000");
        estado(); txt("\x01\x02\x14" "TABAJARA LABS - DEZ/2026");
        rodape("SETAS: ESCOLHER   RETURN: ABRIR", "");
        s = escolhe(MENU, 11, 5, s);
        if (s == 255) { s = 10; continue; }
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
        case 9: f_disco(); break;
        case 10: return;
        }
    }
}
