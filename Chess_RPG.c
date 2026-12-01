/* ============================================================================
 * Aluno:   Arthur Lima De Assis
 * Projeto: RPG Chass
 * Descrição: Jogo de RPG de turnos em terminal com temática de xadrez,
 *            sistema de combate baseado em rolagem de d20, 4 classes jogáveis,
 *            loja, inventário com passivas e progressão em 5 andares.
 * ============================================================================ */

#ifndef _WIN32
    #define _POSIX_C_SOURCE 199309L
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>
#include <time.h>

/* ============================================================================
 * COMPATIBILIDADE ENTRE SISTEMAS OPERACIONAIS (Windows vs Linux/Mac)
 * ============================================================================ */
#ifdef _WIN32
    #include <windows.h>
    #ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
        #define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
    #endif
    static void pausar(int ms) {
        Sleep((DWORD)ms);
    }
#else
    static void pausar(int ms) {
        struct timespec ts;
        ts.tv_sec = ms / 1000;
        ts.tv_nsec = (long)(ms % 1000) * 1000000L;
        nanosleep(&ts, NULL);
    }
#endif

/* ============================================================================
 * CORES ANSI E CONSTANTES DO JOGO
 * ============================================================================ */
#define COR_RESET    "\033[0m"
#define COR_VERMELHO "\033[1;31m" // Ruim: dano, falha crítica, armadilhas, derrota
#define COR_VERDE    "\033[1;32m" // Bom: cura, poção, defesa, vitória, equipado
#define COR_AMARELO  "\033[1;33m" // Ótimo: crítico (20), ouro, loja, level up, lendário
#define COR_CIANO    "\033[1;36m" // Especial: habilidades, energia, d20, status, raro
#define COR_ROXO     "\033[1;35m" // Épico: chefe final, XP, Rainha, eventos, épico
#define COR_CINZA    "\033[90m"   // Fundo vazio das barras de progresso

#define MAX_INVENTARIO 10
#define TOTAL_CATALOGO 6
#define TOTAL_DROPS    10
#define TOTAL_ANDARES  5
#define SALAS_ANDAR    5
#define TIPO_ARMA      1
#define TIPO_ARMADURA  2

#define RARIDADE_COMUM    0
#define RARIDADE_RARO     1
#define RARIDADE_EPICO    2
#define RARIDADE_LENDARIO 3

/* Tipos de efeitos passivos de equipamento */
#define PASSIVA_NENHUMA        0
#define PASSIVA_ROUBO_VIDA     1 // Cura X% do dano causado
#define PASSIVA_MARGEM_CRITICO 2 // Reduz o valor mínimo do d20 para crítico em X
#define PASSIVA_REGEN_ENERGIA  3 // Recupera +X Energia ao fim de cada turno
#define PASSIVA_ESPINHOS       4 // Reflete X de dano quando atingido
#define PASSIVA_REGEN_VIDA     5 // Recupera +X HP ao fim de cada turno
#define PASSIVA_QUEBRA_DEFESA  6 // Ignora X pontos da defesa inimiga
#define PASSIVA_SOBERANIA      7 // Lendária: -X na margem de crítico + 20% roubo de vida
#define PASSIVA_BENCAO_ETERNA  8 // Lendária: +X HP e +X Energia ao fim de cada turno

/* ============================================================================
 * ESTRUTURAS DE DADOS (STRUCTS)
 * ============================================================================ */
typedef struct {
    int id;
    char nome[45];
    int tipo;          // TIPO_ARMA ou TIPO_ARMADURA
    int bonus_atq;
    int bonus_def;
    int preco;
    int raridade;      // RARIDADE_COMUM, RARO, EPICO ou LENDARIO
    int passiva_tipo;  // PASSIVA_*
    int passiva_valor; // Intensidade do efeito passivo
} Equipamento;

typedef struct {
    char nome[50];     // Nome digitado pelo jogador
    int classe;        // 1 = Torre, 2 = Bispo, 3 = Cavalaria, 4 = Rainha
    int nivel;         // Nível atual do personagem
    int xp;            // Experiência acumulada no nível atual
    int xp_prox_nivel; // Experiência necessária para o próximo nível
    int vida;          // Vida atual (HP)
    int vida_max;      // Limite máximo de vida
    int energia;       // Recurso atual para habilidades especiais
    int energia_max;   // Limite máximo de energia
    int ataque;        // Poder de ataque base
    int defesa;        // Defesa base
    int ouro;          // Moedas usadas na Taverna e na Loja
    int pocoes;        // Quantidade de poções de cura
    int andar_atual;   // Progresso na masmorra (1 a 5)

    // Vetor de inventário e slots de equipamento
    Equipamento inventario[MAX_INVENTARIO];
    int qtd_itens;
    int arma_equipada;     // Índice no inventário (-1 = nenhuma)
    int armadura_equipada; // Índice no inventário (-1 = nenhuma)
} Personagem;

typedef struct {
    char nome[50];
    int vida;
    int vida_max;
    int ataque;
    int defesa;
    int recompensa_ouro;
    int recompensa_xp;
} Inimigo;

/* Catálogo de equipamentos disponíveis na loja (Vetor 1D) */
static const Equipamento CATALOGO_LOJA[TOTAL_CATALOGO] = {
    { 1, "Adaga de Peão",          TIPO_ARMA,      4, 0,  30, RARIDADE_COMUM, PASSIVA_NENHUMA, 0 },
    { 2, "Lança de Aço",           TIPO_ARMA,      8, 0,  65, RARIDADE_COMUM, PASSIVA_NENHUMA, 0 },
    { 3, "Espada do Rei Negro",    TIPO_ARMA,     13, 1, 110, RARIDADE_COMUM, PASSIVA_NENHUMA, 0 },
    { 4, "Escudo de Madeira",      TIPO_ARMADURA,  0, 2,  30, RARIDADE_COMUM, PASSIVA_NENHUMA, 0 },
    { 5, "Cota de Malha",          TIPO_ARMADURA,  0, 5,  65, RARIDADE_COMUM, PASSIVA_NENHUMA, 0 },
    { 6, "Armadura da Torre Real", TIPO_ARMADURA,  1, 8, 110, RARIDADE_COMUM, PASSIVA_NENHUMA, 0 }
};

/* Catálogo exclusivo de drops raros, épicos e lendários com passivas (Vetor 1D) */
static const Equipamento CATALOGO_DROPS[TOTAL_DROPS] = {
    /* Raros */
    { 101, "Sabre do Peão Promovido",    TIPO_ARMA,      7,  1,  80, RARIDADE_RARO,     PASSIVA_MARGEM_CRITICO, 1  },
    { 102, "Lança da Cavalaria Real",    TIPO_ARMA,     10,  1, 110, RARIDADE_RARO,     PASSIVA_QUEBRA_DEFESA,  3  },
    { 103, "Broquel de Marfim",          TIPO_ARMADURA,  1,  4,  80, RARIDADE_RARO,     PASSIVA_ESPINHOS,       4  },
    { 104, "Manto do Bispo Branco",      TIPO_ARMADURA,  2,  6, 110, RARIDADE_RARO,     PASSIVA_REGEN_ENERGIA,  5  },

    /* Épicos */
    { 105, "Alabarda da Torre Sombria",  TIPO_ARMA,     14,  3, 160, RARIDADE_EPICO,    PASSIVA_ROUBO_VIDA,     20 },
    { 106, "Cajado do Bispo Carmesim",   TIPO_ARMA,     16,  2, 180, RARIDADE_EPICO,    PASSIVA_REGEN_ENERGIA,  8  },
    { 107, "Couraça do Cavaleiro Negro", TIPO_ARMADURA,  2,  9, 160, RARIDADE_EPICO,    PASSIVA_ESPINHOS,       8  },
    { 108, "Égide de Obsidiana",         TIPO_ARMADURA,  1, 11, 180, RARIDADE_EPICO,    PASSIVA_REGEN_VIDA,     8  },

    /* Lendários */
    { 109, "Lâmina do Xeque-Mate",       TIPO_ARMA,     20,  4, 260, RARIDADE_LENDARIO, PASSIVA_SOBERANIA,      3  },
    { 110, "Armadura da Rainha Eterna",  TIPO_ARMADURA,  5, 13, 260, RARIDADE_LENDARIO, PASSIVA_BENCAO_ETERNA, 10  }
};

/* ============================================================================
 * FUNÇÕES AUXILIARES DE INTERFACE, BARRAS, ENTRADA E DADO (D20)
 * ============================================================================ */
void limpar_tela(void) {
#ifdef _WIN32
    system("cls");
#else
    system("clear");
#endif
}

void limpar_buffer(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF) {}
}

void pausar_enter(void) {
    printf("\nPressione ENTER para continuar...");
    getchar();
}

int ler_opcao(void) {
    int op = -1;
    if (scanf("%d", &op) != 1) {
        op = -1;
    }
    limpar_buffer();
    return op;
}

const char* cor_hp(int atual, int maximo) {
    if (maximo <= 0) return COR_VERMELHO;
    double pct = (double)atual / (double)maximo;
    if (pct > 0.50) return COR_VERDE;
    if (pct > 0.30) return COR_AMARELO;
    return COR_VERMELHO;
}

void desenhar_barra(int atual, int maximo, int largura, const char *cor) {
    if (atual < 0) atual = 0;
    if (atual > maximo) atual = maximo;

    int preenchido = 0;
    if (maximo > 0) {
        preenchido = (atual * largura) / maximo;
        if (atual > 0 && preenchido == 0) {
            preenchido = 1;
        }
    }

    printf("[%s", cor);
    for (int i = 0; i < preenchido; i++) {
        printf("█");
    }
    printf(COR_CINZA);
    for (int i = preenchido; i < largura; i++) {
        printf("░");
    }
    printf(COR_RESET "]");
}

int rolar_d20(const char *quem) {
    printf(COR_CIANO "%s está rolando o d20" COR_RESET, quem);
    fflush(stdout);

    for (int i = 0; i < 3; i++) {
        pausar(350);
        printf(COR_CIANO "." COR_RESET);
        fflush(stdout);
    }

    int resultado = (rand() % 20) + 1;

    if (resultado == 1) {
        printf(COR_VERMELHO " [ %d ]\n" COR_RESET, resultado);
    } else if (resultado == 20) {
        printf(COR_AMARELO " [ %d ]\n" COR_RESET, resultado);
    } else {
        printf(COR_CIANO " [ %d ]\n" COR_RESET, resultado);
    }

    pausar(500);
    return resultado;
}

/* ============================================================================
 * MATRIZ (ARRAY BIDIMENSIONAL): TABULEIRO DA FORTALEZA DE CHASS (5x5)
 * ============================================================================ */
int total_inimigos_andar(int andar) {
    switch (andar) {
        case 1: return 2;
        case 2: return 2;
        case 3: return 3;
        case 4: return 3;
        default: return 1; // 5º andar: Chefe Final
    }
}

void inicializar_tabuleiro(char tabuleiro[TOTAL_ANDARES][SALAS_ANDAR]) {
    for (int andar = 0; andar < TOTAL_ANDARES; andar++) {
        int inimigos = total_inimigos_andar(andar + 1);

        for (int sala = 0; sala < SALAS_ANDAR; sala++) {
            if (andar == TOTAL_ANDARES - 1) {
                // Último andar: sala central guarda o Chefe Final
                tabuleiro[andar][sala] = (sala == 2) ? 'C' : '.';
            } else if (sala == 0) {
                // Primeira sala de cada andar comum possui evento de exploração
                tabuleiro[andar][sala] = 'E';
            } else if (sala <= inimigos) {
                // Salas seguintes guardam os inimigos daquele andar
                tabuleiro[andar][sala] = 'I';
            } else {
                // Salas vazias
                tabuleiro[andar][sala] = '.';
            }
        }
    }
}

void exibir_tabuleiro(const char tabuleiro[TOTAL_ANDARES][SALAS_ANDAR], int andar_atual) {
    printf(COR_AMARELO "\n=== TABULEIRO DA FORTALEZA (MAPA 5x5) ===\n" COR_RESET);
    for (int andar = 0; andar < TOTAL_ANDARES; andar++) {
        printf(" Andar %d: ", andar + 1);
        for (int sala = 0; sala < SALAS_ANDAR; sala++) {
            char celula = tabuleiro[andar][sala];
            if (celula == 'X') {
                printf(COR_VERDE "[X]" COR_RESET);
            } else if (celula == 'C') {
                printf(COR_ROXO "[C]" COR_RESET);
            } else if (celula == 'I') {
                printf(COR_VERMELHO "[I]" COR_RESET);
            } else if (celula == 'E') {
                printf(COR_CIANO "[E]" COR_RESET);
            } else {
                printf(COR_CINZA "[.]" COR_RESET);
            }
        }
        if (andar + 1 == andar_atual) {
            printf(COR_AMARELO "  <-- Próximo" COR_RESET);
        }
        printf("\n");
    }
    printf(" Legenda: " COR_CIANO "[E]" COR_RESET " Evento | "
           COR_VERMELHO "[I]" COR_RESET " Inimigo | "
           COR_ROXO "[C]" COR_RESET " Chefe | "
           COR_VERDE "[X]" COR_RESET " Concluído\n");
}

/* ============================================================================
 * FUNÇÕES DE ATRIBUTOS, EQUIPAMENTOS, PASSIVAS E EXPERIÊNCIA (XP)
 * ============================================================================ */
const char* nome_classe(int classe) {
    switch (classe) {
        case 1: return "Torre";
        case 2: return "Bispo";
        case 3: return "Cavalaria";
        case 4: return "Rainha";
        default: return "Aventureiro";
    }
}

const char* artigo_classe(int classe) {
    return (classe == 2) ? "do" : "da";
}

const char* nome_tipo_equipamento(int tipo) {
    return (tipo == TIPO_ARMA) ? "Arma" : "Armadura";
}

const char* nome_raridade(int raridade) {
    switch (raridade) {
        case RARIDADE_RARO:     return "Raro";
        case RARIDADE_EPICO:    return "Épico";
        case RARIDADE_LENDARIO: return "Lendário";
        default:                return "Comum";
    }
}

const char* cor_raridade(int raridade) {
    switch (raridade) {
        case RARIDADE_RARO:     return COR_CIANO;
        case RARIDADE_EPICO:    return COR_ROXO;
        case RARIDADE_LENDARIO: return COR_AMARELO;
        default:                return COR_VERDE;
    }
}

void formatar_passiva(const Equipamento *item, char *buf, size_t tam) {
    switch (item->passiva_tipo) {
        case PASSIVA_ROUBO_VIDA:
            snprintf(buf, tam, "Roubo de Vida (%d%% do dano)", item->passiva_valor);
            break;
        case PASSIVA_MARGEM_CRITICO:
            snprintf(buf, tam, "Crítico no d20 em %d+", 20 - item->passiva_valor);
            break;
        case PASSIVA_REGEN_ENERGIA:
            snprintf(buf, tam, "+%d Energia/turno", item->passiva_valor);
            break;
        case PASSIVA_ESPINHOS:
            snprintf(buf, tam, "Espinhos (reflete %d dano)", item->passiva_valor);
            break;
        case PASSIVA_REGEN_VIDA:
            snprintf(buf, tam, "+%d HP/turno", item->passiva_valor);
            break;
        case PASSIVA_QUEBRA_DEFESA:
            snprintf(buf, tam, "Ignora %d DEF inimiga", item->passiva_valor);
            break;
        case PASSIVA_SOBERANIA:
            snprintf(buf, tam, "Crítico %d+ e Roubo de Vida 20%%", 20 - item->passiva_valor);
            break;
        case PASSIVA_BENCAO_ETERNA:
            snprintf(buf, tam, "+%d HP e +%d Energia/turno", item->passiva_valor, item->passiva_valor);
            break;
        default:
            snprintf(buf, tam, "Nenhuma");
            break;
    }
}

int bonus_roubo_vida(const Personagem *p) {
    int total = 0;
    int slots[2] = { p->arma_equipada, p->armadura_equipada };
    for (int i = 0; i < 2; i++) {
        int idx = slots[i];
        if (idx >= 0 && idx < p->qtd_itens) {
            if (p->inventario[idx].passiva_tipo == PASSIVA_ROUBO_VIDA) {
                total += p->inventario[idx].passiva_valor;
            } else if (p->inventario[idx].passiva_tipo == PASSIVA_SOBERANIA) {
                total += 20;
            }
        }
    }
    return total;
}

int reducao_margem_critico(const Personagem *p) {
    int total = 0;
    int slots[2] = { p->arma_equipada, p->armadura_equipada };
    for (int i = 0; i < 2; i++) {
        int idx = slots[i];
        if (idx >= 0 && idx < p->qtd_itens) {
            if (p->inventario[idx].passiva_tipo == PASSIVA_MARGEM_CRITICO ||
                p->inventario[idx].passiva_tipo == PASSIVA_SOBERANIA) {
                total += p->inventario[idx].passiva_valor;
            }
        }
    }
    return total;
}

int bonus_regen_energia(const Personagem *p) {
    int total = 0;
    int slots[2] = { p->arma_equipada, p->armadura_equipada };
    for (int i = 0; i < 2; i++) {
        int idx = slots[i];
        if (idx >= 0 && idx < p->qtd_itens) {
            if (p->inventario[idx].passiva_tipo == PASSIVA_REGEN_ENERGIA ||
                p->inventario[idx].passiva_tipo == PASSIVA_BENCAO_ETERNA) {
                total += p->inventario[idx].passiva_valor;
            }
        }
    }
    return total;
}

int bonus_regen_vida(const Personagem *p) {
    int total = 0;
    int slots[2] = { p->arma_equipada, p->armadura_equipada };
    for (int i = 0; i < 2; i++) {
        int idx = slots[i];
        if (idx >= 0 && idx < p->qtd_itens) {
            if (p->inventario[idx].passiva_tipo == PASSIVA_REGEN_VIDA ||
                p->inventario[idx].passiva_tipo == PASSIVA_BENCAO_ETERNA) {
                total += p->inventario[idx].passiva_valor;
            }
        }
    }
    return total;
}

int bonus_espinhos(const Personagem *p) {
    int total = 0;
    int slots[2] = { p->arma_equipada, p->armadura_equipada };
    for (int i = 0; i < 2; i++) {
        int idx = slots[i];
        if (idx >= 0 && idx < p->qtd_itens &&
            p->inventario[idx].passiva_tipo == PASSIVA_ESPINHOS) {
            total += p->inventario[idx].passiva_valor;
        }
    }
    return total;
}

int bonus_quebra_defesa(const Personagem *p) {
    int total = 0;
    int slots[2] = { p->arma_equipada, p->armadura_equipada };
    for (int i = 0; i < 2; i++) {
        int idx = slots[i];
        if (idx >= 0 && idx < p->qtd_itens &&
            p->inventario[idx].passiva_tipo == PASSIVA_QUEBRA_DEFESA) {
            total += p->inventario[idx].passiva_valor;
        }
    }
    return total;
}

int ataque_total(const Personagem *p) {
    int total = p->ataque;
    if (p->arma_equipada >= 0 && p->arma_equipada < p->qtd_itens) {
        total += p->inventario[p->arma_equipada].bonus_atq;
    }
    if (p->armadura_equipada >= 0 && p->armadura_equipada < p->qtd_itens) {
        total += p->inventario[p->armadura_equipada].bonus_atq;
    }
    return total;
}

int defesa_total(const Personagem *p) {
    int total = p->defesa;
    if (p->arma_equipada >= 0 && p->arma_equipada < p->qtd_itens) {
        total += p->inventario[p->arma_equipada].bonus_def;
    }
    if (p->armadura_equipada >= 0 && p->armadura_equipada < p->qtd_itens) {
        total += p->inventario[p->armadura_equipada].bonus_def;
    }
    return total;
}

int ja_possui_equipamento(const Personagem *p, int id_item) {
    for (int i = 0; i < p->qtd_itens; i++) {
        if (p->inventario[i].id == id_item) {
            return 1;
        }
    }
    return 0;
}

void exibir_passivas_ativas(const Personagem *p) {
    int roubo    = bonus_roubo_vida(p);
    int crit_red = reducao_margem_critico(p);
    int reg_hp   = bonus_regen_vida(p);
    int reg_en   = bonus_regen_energia(p);
    int espinhos = bonus_espinhos(p);
    int quebra   = bonus_quebra_defesa(p);

    if (roubo == 0 && crit_red == 0 && reg_hp == 0 &&
        reg_en == 0 && espinhos == 0 && quebra == 0) {
        return;
    }

    int primeiro = 1;
    printf(" Passivas: " COR_ROXO);
    if (roubo > 0) {
        printf("%sRoubo Vida %d%%", primeiro ? "" : " | ", roubo);
        primeiro = 0;
    }
    if (crit_red > 0) {
        int limiar = 20 - crit_red;
        if (limiar < 12) limiar = 12;
        printf("%sCrítico %d+", primeiro ? "" : " | ", limiar);
        primeiro = 0;
    }
    if (quebra > 0) {
        printf("%s-%d DEF inim.", primeiro ? "" : " | ", quebra);
        primeiro = 0;
    }
    if (espinhos > 0) {
        printf("%sEspinhos %d", primeiro ? "" : " | ", espinhos);
        primeiro = 0;
    }
    if (reg_hp > 0) {
        printf("%s+%d HP/turno", primeiro ? "" : " | ", reg_hp);
        primeiro = 0;
    }
    if (reg_en > 0) {
        printf("%s+%d En/turno", primeiro ? "" : " | ", reg_en);
    }
    printf(COR_RESET "\n");
}

void exibir_status(const Personagem *p) {
    const char *cor_vida = cor_hp(p->vida, p->vida_max);
    int atq = ataque_total(p);
    int def = defesa_total(p);

    const char *nome_arma = "Nenhuma";
    const char *cor_arma = COR_CINZA;
    if (p->arma_equipada >= 0 && p->arma_equipada < p->qtd_itens) {
        nome_arma = p->inventario[p->arma_equipada].nome;
        cor_arma = cor_raridade(p->inventario[p->arma_equipada].raridade);
    }

    const char *nome_armadura = "Nenhuma";
    const char *cor_armadura = COR_CINZA;
    if (p->armadura_equipada >= 0 && p->armadura_equipada < p->qtd_itens) {
        nome_armadura = p->inventario[p->armadura_equipada].nome;
        cor_armadura = cor_raridade(p->inventario[p->armadura_equipada].raridade);
    }

    printf(COR_CIANO "============================================================\n" COR_RESET);
    printf(" %s (%s) | Nv.%d | Andar: %d/5 | " COR_AMARELO "Ouro: %d\n" COR_RESET,
           p->nome, nome_classe(p->classe), p->nivel, p->andar_atual, p->ouro);

    printf(" HP:      ");
    desenhar_barra(p->vida, p->vida_max, 20, cor_vida);
    printf(" %s%3d/%-3d" COR_RESET " | ATQ: %d | DEF: %d\n",
           cor_vida, p->vida, p->vida_max, atq, def);

    printf(" Energia: ");
    desenhar_barra(p->energia, p->energia_max, 20, COR_CIANO);
    printf(" " COR_CIANO "%3d/%-3d" COR_RESET " | Poções: %d\n",
           p->energia, p->energia_max, p->pocoes);

    printf(" XP:      ");
    desenhar_barra(p->xp, p->xp_prox_nivel, 20, COR_ROXO);
    printf(" " COR_ROXO "%3d/%-3d" COR_RESET " | Mochila: %d/%d\n",
           p->xp, p->xp_prox_nivel, p->qtd_itens, MAX_INVENTARIO);

    printf(" Equip.:  Arma: %s%s" COR_RESET " | Armadura: %s%s\n" COR_RESET,
           cor_arma, nome_arma, cor_armadura, nome_armadura);
    exibir_passivas_ativas(p);
    printf(COR_CIANO "============================================================\n" COR_RESET);
}

void ganhar_xp(Personagem *p, int quantidade) {
    if (quantidade <= 0) return;

    p->xp += quantidade;
    printf(COR_ROXO "+%d XP ganhos!\n" COR_RESET, quantidade);

    while (p->xp >= p->xp_prox_nivel) {
        p->xp -= p->xp_prox_nivel;
        p->nivel++;
        p->xp_prox_nivel += 30;

        int ganho_hp = 0, ganho_energia = 0, ganho_atq = 0, ganho_def = 0;

        switch (p->classe) {
            case 1: // Torre
                ganho_hp = 18; ganho_energia = 5;  ganho_atq = 2; ganho_def = 2;
                break;
            case 2: // Bispo
                ganho_hp = 10; ganho_energia = 15; ganho_atq = 4; ganho_def = 1;
                break;
            case 3: // Cavalaria
                ganho_hp = 14; ganho_energia = 8;  ganho_atq = 3; ganho_def = 1;
                break;
            default: // Rainha
                ganho_hp = 15; ganho_energia = 10; ganho_atq = 3; ganho_def = 2;
                break;
        }

        p->vida_max += ganho_hp;
        p->energia_max += ganho_energia;
        p->ataque += ganho_atq;
        p->defesa += ganho_def;

        p->vida = p->vida_max;
        p->energia = p->energia_max;

        printf(COR_AMARELO "\n*** SUBIU DE NÍVEL! %s alcançou o Nível %d! ***\n" COR_RESET,
               p->nome, p->nivel);
        printf(COR_VERDE "  +%d HP Máx | +%d Energia Máx | +%d ATQ | +%d DEF\n" COR_RESET,
               ganho_hp, ganho_energia, ganho_atq, ganho_def);
        printf(COR_CIANO "  (HP e Energia totalmente restaurados!)\n" COR_RESET);
    }
}

/* ============================================================================
 * SISTEMA DE DROP DE EQUIPAMENTOS RAROS (INIMIGOS E BAÚS)
 * ============================================================================ */
static int sortear_equipamento_raridade(const Personagem *p, int raridade, Equipamento *out) {
    int candidatos[TOTAL_DROPS];
    int qtd = 0;

    for (int i = 0; i < TOTAL_DROPS; i++) {
        if (CATALOGO_DROPS[i].raridade == raridade && !ja_possui_equipamento(p, CATALOGO_DROPS[i].id)) {
            candidatos[qtd++] = i;
        }
    }

    if (qtd == 0) {
        for (int i = 0; i < TOTAL_DROPS; i++) {
            if (CATALOGO_DROPS[i].raridade == raridade) {
                candidatos[qtd++] = i;
            }
        }
    }

    if (qtd == 0) return 0;

    *out = CATALOGO_DROPS[candidatos[rand() % qtd]];
    return 1;
}

static void receber_drop(Personagem *p, Equipamento item, const char *origem) {
    const char *cor = cor_raridade(item.raridade);
    char desc_passiva[80];
    formatar_passiva(&item, desc_passiva, sizeof(desc_passiva));

    printf("\n%s============================================================\n" COR_RESET, cor);
    printf("%s  *** TESOURO ENCONTRADO (%s)! ***\n" COR_RESET, cor, origem);
    printf("  Item: %s[%s] %s" COR_RESET " (%s)\n",
           cor, nome_raridade(item.raridade), item.nome, nome_tipo_equipamento(item.tipo));
    printf("  Bônus: " COR_VERDE "+%d ATQ, +%d DEF" COR_RESET " | Valor de venda: "
           COR_AMARELO "%d Ouro\n" COR_RESET,
           item.bonus_atq, item.bonus_def, item.preco / 2);
    printf("  Passiva: " COR_ROXO "%s\n" COR_RESET, desc_passiva);

    int idx_atual = (item.tipo == TIPO_ARMA) ? p->arma_equipada : p->armadura_equipada;
    if (idx_atual >= 0 && idx_atual < p->qtd_itens) {
        Equipamento eq = p->inventario[idx_atual];
        char desc_atual[80];
        formatar_passiva(&eq, desc_atual, sizeof(desc_atual));
        printf("  Equipado atual: %s%s" COR_RESET " (+%d ATQ, +%d DEF | Passiva: %s)\n",
               cor_raridade(eq.raridade), eq.nome, eq.bonus_atq, eq.bonus_def, desc_atual);
    } else {
        printf("  Equipado atual: Nenhum (%s)\n", nome_tipo_equipamento(item.tipo));
    }
    printf("%s============================================================\n" COR_RESET, cor);

    if (ja_possui_equipamento(p, item.id)) {
        int ouro_extra = item.preco / 2;
        p->ouro += ouro_extra;
        printf(COR_AMARELO "Você já possui %s! O item duplicado foi convertido em +%d moedas de ouro.\n" COR_RESET,
               item.nome, ouro_extra);
        return;
    }

    int novo_idx = -1;

    if (p->qtd_itens >= MAX_INVENTARIO) {
        int valor_ouro = item.preco / 2;
        printf(COR_VERMELHO "\nSua mochila está cheia (%d/%d)!\n" COR_RESET, p->qtd_itens, MAX_INVENTARIO);
        printf("1 - Substituir um item da mochila\n");
        printf("2 - Converter o tesouro em ouro (" COR_AMARELO "+%d Ouro" COR_RESET ")\n", valor_ouro);

        int op = 0;
        while (op != 1 && op != 2) {
            printf("Escolha: ");
            op = ler_opcao();
            if (op != 1 && op != 2) {
                printf(COR_VERMELHO "Opção inválida! Digite 1 ou 2.\n" COR_RESET);
            }
        }

        if (op == 2) {
            p->ouro += valor_ouro;
            printf(COR_AMARELO "Você converteu %s em +%d moedas de ouro!\n" COR_RESET,
                   item.nome, valor_ouro);
            return;
        }

        printf("\nEscolha o item da mochila para descartar (0 para converter o drop em ouro):\n");
        for (int i = 0; i < p->qtd_itens; i++) {
            Equipamento atual = p->inventario[i];
            int equipado = (i == p->arma_equipada || i == p->armadura_equipada);
            char p_atual[80];
            formatar_passiva(&atual, p_atual, sizeof(p_atual));
            printf("%d - %s%-26s" COR_RESET " [%-8s] (+%d ATQ, +%d DEF | %s)",
                   i + 1, cor_raridade(atual.raridade), atual.nome,
                   nome_tipo_equipamento(atual.tipo),
                   atual.bonus_atq, atual.bonus_def, p_atual);
            if (equipado) {
                printf(" " COR_VERDE "[EQUIPADO]" COR_RESET);
            }
            printf("\n");
        }

        int esc = -1;
        while (esc < 0 || esc > p->qtd_itens) {
            printf("Número do item a descartar: ");
            esc = ler_opcao();
            if (esc < 0 || esc > p->qtd_itens) {
                printf(COR_VERMELHO "Opção inválida!\n" COR_RESET);
            }
        }

        if (esc == 0) {
            p->ouro += valor_ouro;
            printf(COR_AMARELO "Tesouro convertido em +%d moedas de ouro!\n" COR_RESET, valor_ouro);
            return;
        }

        novo_idx = esc - 1;
        if (p->arma_equipada == novo_idx) p->arma_equipada = -1;
        if (p->armadura_equipada == novo_idx) p->armadura_equipada = -1;

        printf(COR_AMARELO "Você descartou %s e guardou %s na mochila!\n" COR_RESET,
               p->inventario[novo_idx].nome, item.nome);
        p->inventario[novo_idx] = item;
    } else {
        novo_idx = p->qtd_itens;
        p->inventario[novo_idx] = item;
        p->qtd_itens++;
    }

    printf("\nDeseja equipar %s%s" COR_RESET " agora? (1 - Sim | 2 - Não): ", cor, item.nome);
    int equipar = 0;
    while (equipar != 1 && equipar != 2) {
        equipar = ler_opcao();
        if (equipar != 1 && equipar != 2) {
            printf(COR_VERMELHO "Digite 1 (Sim) ou 2 (Não): " COR_RESET);
        }
    }

    if (equipar == 1) {
        if (item.tipo == TIPO_ARMA) {
            p->arma_equipada = novo_idx;
        } else {
            p->armadura_equipada = novo_idx;
        }
        printf(COR_VERDE "%s equipado com sucesso!\n" COR_RESET, item.nome);
    } else {
        printf("Item guardado na mochila.\n");
    }
}

void tentar_drop_bau(Personagem *p, int dado) {
    int chance = (dado == 20) ? 100 : 40;
    if ((rand() % 100) >= chance) {
        return;
    }

    int rolagem = rand() % 100;
    int raridade = RARIDADE_RARO;

    if (dado == 20) {
        if (p->andar_atual <= 2) {
            if (rolagem < 55)      raridade = RARIDADE_RARO;
            else if (rolagem < 95) raridade = RARIDADE_EPICO;
            else                   raridade = RARIDADE_LENDARIO;
        } else {
            if (rolagem < 25)      raridade = RARIDADE_RARO;
            else if (rolagem < 80) raridade = RARIDADE_EPICO;
            else                   raridade = RARIDADE_LENDARIO;
        }
    } else {
        if (p->andar_atual <= 2) {
            raridade = (rolagem < 80) ? RARIDADE_RARO : RARIDADE_EPICO;
        } else {
            if (rolagem < 45)      raridade = RARIDADE_RARO;
            else if (rolagem < 90) raridade = RARIDADE_EPICO;
            else                   raridade = RARIDADE_LENDARIO;
        }
    }

    Equipamento drop;
    if (sortear_equipamento_raridade(p, raridade, &drop)) {
        receber_drop(p, drop, "BAÚ DA MASMORRA");
    }
}

void tentar_drop_inimigo(Personagem *p, int andar, const char *nome_inimigo) {
    int chance = 30;
    if (andar == 3)      chance = 35;
    else if (andar == 4) chance = 40;
    else if (andar >= 5) chance = 100; // Chefe sempre garante drop lendário

    if ((rand() % 100) >= chance) {
        return;
    }

    int rolagem = rand() % 100;
    int raridade = RARIDADE_RARO;

    if (andar >= 5) {
        raridade = RARIDADE_LENDARIO;
    } else if (andar == 4) {
        if (rolagem < 25)      raridade = RARIDADE_RARO;
        else if (rolagem < 85) raridade = RARIDADE_EPICO;
        else                   raridade = RARIDADE_LENDARIO;
    } else if (andar == 3) {
        if (rolagem < 50)      raridade = RARIDADE_RARO;
        else if (rolagem < 95) raridade = RARIDADE_EPICO;
        else                   raridade = RARIDADE_LENDARIO;
    } else if (andar == 2) {
        raridade = (rolagem < 75) ? RARIDADE_RARO : RARIDADE_EPICO;
    } else {
        raridade = (rolagem < 90) ? RARIDADE_RARO : RARIDADE_EPICO;
    }

    Equipamento drop;
    if (sortear_equipamento_raridade(p, raridade, &drop)) {
        receber_drop(p, drop, nome_inimigo);
    }
}

Personagem criar_personagem(void) {
    Personagem p;
    memset(&p, 0, sizeof(Personagem));

    limpar_tela();
    printf(COR_AMARELO "=== CRIAÇÃO DE PERSONAGEM ===\n\n" COR_RESET);

    /* Repetição com condição final (do while) */
    do {
        printf("Digite o nome do seu herói: ");
        if (fgets(p.nome, sizeof(p.nome), stdin) == NULL) {
            p.nome[0] = '\0';
            continue;
        }

        if (strchr(p.nome, '\n') == NULL) {
            limpar_buffer();
        } else {
            p.nome[strcspn(p.nome, "\n")] = '\0';
        }

        if (p.nome[0] == '\0') {
            printf(COR_VERMELHO "O nome não pode ficar vazio!\n" COR_RESET);
        }
    } while (p.nome[0] == '\0');

    int escolha = 0;
    while (escolha < 1 || escolha > 4) {
        limpar_tela();
        printf("Escolha a ordem de combate de " COR_AMARELO "%s" COR_RESET ":\n\n", p.nome);

        printf(COR_CIANO "1 - Torre" COR_RESET "     (HP: 130 | Energia: 30 | ATQ: 15 | DEF: 6)\n");
        printf("    Especial: Impacto de Muralha (dano pesado baseado na defesa)\n\n");

        printf(COR_CIANO "2 - Bispo" COR_RESET "     (HP: 85  | Energia: 80 | ATQ: 24 | DEF: 2)\n");
        printf("    Especial: Julgamento Sagrado (dano mágico alto + cura 15 HP)\n\n");

        printf(COR_CIANO "3 - Cavalaria" COR_RESET " (HP: 100 | Energia: 50 | ATQ: 20 | DEF: 3)\n");
        printf("    Especial: Carga de Lança (crítico no d20 a partir de 15!)\n\n");

        printf(COR_ROXO "4 - Rainha" COR_RESET "    (HP: 110 | Energia: 60 | ATQ: 21 | DEF: 4)\n");
        printf("    Especial: Xeque-Mate (ignora defesa do inimigo + ativa defesa no turno)\n\n");

        printf("Opção: ");
        escolha = ler_opcao();
    }

    p.classe = escolha;
    p.nivel = 1;
    p.xp = 0;
    p.xp_prox_nivel = 50;
    p.ouro = 30;
    p.pocoes = 2;
    p.andar_atual = 1;
    p.qtd_itens = 0;
    p.arma_equipada = -1;
    p.armadura_equipada = -1;

    if (escolha == 1) {
        p.vida_max = 130; p.energia_max = 30; p.ataque = 15; p.defesa = 6;
    } else if (escolha == 2) {
        p.vida_max = 85;  p.energia_max = 80; p.ataque = 24; p.defesa = 2;
    } else if (escolha == 3) {
        p.vida_max = 100; p.energia_max = 50; p.ataque = 20; p.defesa = 3;
    } else {
        p.vida_max = 110; p.energia_max = 60; p.ataque = 21; p.defesa = 4;
    }

    p.vida = p.vida_max;
    p.energia = p.energia_max;

    printf(COR_VERDE "\nHerói criado! Preparando jornada para %s, da ordem %s %s...\n" COR_RESET,
           p.nome, artigo_classe(p.classe), nome_classe(p.classe));
    pausar(1500);

    return p;
}

/* ============================================================================
 * SISTEMA DE INVENTÁRIO
 * ============================================================================ */
void gerenciar_inventario(Personagem *p) {
    int op = -1;

    while (op != 0) {
        limpar_tela();
        exibir_status(p);

        printf(COR_CIANO "\n=== INVENTÁRIO E EQUIPAMENTOS ===\n" COR_RESET);
        printf("Atributos base: ATQ %d | DEF %d   ->   Totais com equipamento: "
               COR_VERDE "ATQ %d | DEF %d\n\n" COR_RESET,
               p->ataque, p->defesa, ataque_total(p), defesa_total(p));

        if (p->qtd_itens == 0) {
            printf("Sua mochila está vazia. Visite o Ferreiro ou explore a masmorra para achar itens!\n");
            pausar_enter();
            return;
        }

        for (int i = 0; i < p->qtd_itens; i++) {
            Equipamento item = p->inventario[i];
            int equipado = (i == p->arma_equipada || i == p->armadura_equipada);
            const char *cor = cor_raridade(item.raridade);

            printf("%d - %s%-26s" COR_RESET " [%-8s] %s[%-8s]" COR_RESET " (+%2d ATQ, +%2d DEF)",
                   i + 1, cor, item.nome, nome_tipo_equipamento(item.tipo),
                   cor, nome_raridade(item.raridade),
                   item.bonus_atq, item.bonus_def);

            if (equipado) {
                printf(" " COR_VERDE "[EQUIPADO]" COR_RESET);
            }
            printf("\n");

            if (item.passiva_tipo != PASSIVA_NENHUMA) {
                char desc[80];
                formatar_passiva(&item, desc, sizeof(desc));
                printf("    " COR_ROXO "Passiva: %s\n" COR_RESET, desc);
            }
        }

        printf("\nDigite o número do item para equipar/desequipar (0 para voltar): ");
        op = ler_opcao();

        if (op == 0) {
            break;
        } else if (op >= 1 && op <= p->qtd_itens) {
            int idx = op - 1;
            Equipamento *item = &p->inventario[idx];

            if (item->tipo == TIPO_ARMA) {
                if (p->arma_equipada == idx) {
                    p->arma_equipada = -1;
                    printf(COR_AMARELO "\nVocê guardou %s na mochila.\n" COR_RESET, item->nome);
                } else {
                    p->arma_equipada = idx;
                    printf(COR_VERDE "\nVocê equipou %s!\n" COR_RESET, item->nome);
                }
            } else {
                if (p->armadura_equipada == idx) {
                    p->armadura_equipada = -1;
                    printf(COR_AMARELO "\nVocê removeu %s.\n" COR_RESET, item->nome);
                } else {
                    p->armadura_equipada = idx;
                    printf(COR_VERDE "\nVocê vestiu %s!\n" COR_RESET, item->nome);
                }
            }
            pausar(1200);
        } else {
            printf(COR_VERMELHO "\nOpção inválida!\n" COR_RESET);
            pausar(1000);
        }
    }
}

/* ============================================================================
 * EVENTOS ALEATÓRIOS DE EXPLORAÇÃO (ANTES DA BATALHA)
 * ============================================================================ */
void evento_exploracao(Personagem *p, char tabuleiro[TOTAL_ANDARES][SALAS_ANDAR]) {
    if (p->andar_atual == 5) return;

    limpar_tela();
    exibir_status(p);
    printf(COR_ROXO "\n=== EXPLORANDO O %dº ANDAR ===\n\n" COR_RESET, p->andar_atual);

    int sorteio = rand() % 3;

    if (sorteio == 0) {
        printf("Você encontrou um " COR_AMARELO "baú de ferro" COR_RESET " coberto de poeira no corredor!\n");
        printf("1 - Tentar abrir (Teste de d20: precisa tirar 10 ou mais)\n");
        printf("2 - Ignorar e seguir em frente\n");

        int op = 0;
        while (op != 1 && op != 2) {
            printf("Escolha: ");
            op = ler_opcao();
            if (op != 1 && op != 2) {
                printf(COR_VERMELHO "Opção inválida! Digite 1 ou 2.\n" COR_RESET);
            }
        }

        if (op == 1) {
            printf("\n");
            int dado = rolar_d20(p->nome);
            if (dado == 1) {
                printf(COR_VERMELHO "Armadilha! Uma agulha envenenada atingiu sua mão (-10 HP).\n" COR_RESET);
                p->vida -= 10;
                if (p->vida < 1) p->vida = 1;
            } else if (dado >= 10) {
                int ouro_achado = 15 + (rand() % 16);
                p->ouro += ouro_achado;
                printf(COR_AMARELO "Sucesso! Você destrancou o baú e encontrou %d moedas de ouro!\n" COR_RESET,
                       ouro_achado);
                if (dado == 20) {
                    p->pocoes++;
                    printf(COR_VERDE "Crítico! Havia também uma Poção de Cura escondida no fundo!\n" COR_RESET);
                    ganhar_xp(p, 25);
                } else {
                    ganhar_xp(p, 15);
                }

                tentar_drop_bau(p, dado);
            } else {
                printf("A fechadura emperrou e você não conseguiu abrir o baú.\n");
            }
        } else {
            printf("\nVocê decidiu não arriscar e seguiu pelo corredor.\n");
        }

    } else if (sorteio == 1) {
        printf("Você encontrou uma pequena " COR_CIANO "fonte de água cristalina" COR_RESET " brilhando no escuro.\n");
        printf("Ao beber dela, suas feridas se fecham parcialmente!\n");
        p->vida += 20;
        if (p->vida > p->vida_max) p->vida = p->vida_max;
        p->energia += 15;
        if (p->energia > p->energia_max) p->energia = p->energia_max;
        printf(COR_VERDE "(+20 HP e +15 Energia recuperados!)\n" COR_RESET);

    } else {
        printf(COR_VERMELHO "O chão cede sob seus pés! Dardos disparam das paredes!\n" COR_RESET);
        printf("Role o d20 para tentar desviar (precisa tirar 11 ou mais)...\n\n");
        pausar(1000);

        int dado = rolar_d20(p->nome);
        if (dado >= 11) {
            printf(COR_VERDE "Reflexos rápidos! Você saltou e escapou sem nenhum arranhão!\n" COR_RESET);
            ganhar_xp(p, 15);
        } else {
            int dano = 12 - (defesa_total(p) / 2);
            if (dano < 4) dano = 4;
            p->vida -= dano;
            if (p->vida < 1) p->vida = 1;
            printf(COR_VERMELHO "Você foi atingido de raspão e perdeu %d HP!\n" COR_RESET, dano);
        }
    }

    // Marca a sala de evento do andar atual como concluída na matriz
    tabuleiro[p->andar_atual - 1][0] = 'X';
    pausar_enter();
}

/* ============================================================================
 * SISTEMA DE MASMORRA, ONDAS DE INIMIGOS E COMBATE COM D20 + PASSIVAS
 * ============================================================================ */
Inimigo gerar_inimigo(int andar, int numero_onda) {
    Inimigo ini;

    switch (andar) {
        case 1:
            if (numero_onda == 1) {
                strcpy(ini.nome, "Goblin Saqueador");
                ini.vida_max = 50;  ini.ataque = 10; ini.defesa = 1;
                ini.recompensa_ouro = 20; ini.recompensa_xp = 30;
            } else {
                strcpy(ini.nome, "Peão Corrompido");
                ini.vida_max = 60;  ini.ataque = 12; ini.defesa = 2;
                ini.recompensa_ouro = 25; ini.recompensa_xp = 40;
            }
            break;

        case 2:
            if (numero_onda == 1) {
                strcpy(ini.nome, "Esqueleto Lanceiro");
                ini.vida_max = 75;  ini.ataque = 15; ini.defesa = 3;
                ini.recompensa_ouro = 30; ini.recompensa_xp = 50;
            } else {
                strcpy(ini.nome, "Arqueiro das Sombras");
                ini.vida_max = 80;  ini.ataque = 17; ini.defesa = 2;
                ini.recompensa_ouro = 35; ini.recompensa_xp = 55;
            }
            break;

        case 3:
            if (numero_onda == 1) {
                strcpy(ini.nome, "Gárgula de Pedra");
                ini.vida_max = 95;  ini.ataque = 18; ini.defesa = 6;
                ini.recompensa_ouro = 35; ini.recompensa_xp = 65;
            } else if (numero_onda == 2) {
                strcpy(ini.nome, "Torre Profanada");
                ini.vida_max = 110; ini.ataque = 19; ini.defesa = 7;
                ini.recompensa_ouro = 40; ini.recompensa_xp = 75;
            } else {
                strcpy(ini.nome, "Feiticeiro do Abismo");
                ini.vida_max = 90;  ini.ataque = 22; ini.defesa = 4;
                ini.recompensa_ouro = 45; ini.recompensa_xp = 80;
            }
            break;

        case 4:
            if (numero_onda == 1) {
                strcpy(ini.nome, "Cavaleiro Caído");
                ini.vida_max = 120; ini.ataque = 22; ini.defesa = 5;
                ini.recompensa_ouro = 45; ini.recompensa_xp = 90;
            } else if (numero_onda == 2) {
                strcpy(ini.nome, "Guarda Real Sombrio");
                ini.vida_max = 135; ini.ataque = 24; ini.defesa = 7;
                ini.recompensa_ouro = 55; ini.recompensa_xp = 100;
            } else {
                strcpy(ini.nome, "Bispo Apóstata");
                ini.vida_max = 125; ini.ataque = 26; ini.defesa = 6;
                ini.recompensa_ouro = 65; ini.recompensa_xp = 115;
            }
            break;

        default:
            strcpy(ini.nome, "Lorde das Cinzas (CHEFE)");
            ini.vida_max = 320; ini.ataque = 28; ini.defesa = 8;
            ini.recompensa_ouro = 200; ini.recompensa_xp = 250;
            break;
    }

    ini.vida = ini.vida_max;
    return ini;
}

void exibir_status_inimigo(Inimigo ini, int onda_atual, int total_ondas) {
    if (total_ondas > 1) {
        printf(COR_VERMELHO " INIMIGO (%d/%d): %s\n" COR_RESET, onda_atual, total_ondas, ini.nome);
    } else {
        printf(COR_VERMELHO " INIMIGO: %s\n" COR_RESET, ini.nome);
    }
    printf(" HP:      ");
    desenhar_barra(ini.vida, ini.vida_max, 20, COR_VERMELHO);
    printf(" " COR_VERMELHO "%3d/%-3d" COR_RESET " | ATQ: %d | DEF: %d\n",
           ini.vida, ini.vida_max, ini.ataque, ini.defesa);
    printf(COR_CIANO "============================================================\n\n" COR_RESET);
}

static void aplicar_roubo_vida(Personagem *p, int dano_causado) {
    int pct = bonus_roubo_vida(p);
    if (pct <= 0 || dano_causado <= 0) return;

    int cura = (dano_causado * pct) / 100;
    if (cura < 1) cura = 1;

    int hp_antes = p->vida;
    p->vida += cura;
    if (p->vida > p->vida_max) p->vida = p->vida_max;
    int curado = p->vida - hp_antes;

    if (curado > 0) {
        printf(COR_VERDE "  [Passiva - Roubo de Vida] +%d HP drenados do inimigo!\n" COR_RESET, curado);
    }
}

void batalha(Personagem *p, char tabuleiro[TOTAL_ANDARES][SALAS_ANDAR]) {
    int total_ondas = total_inimigos_andar(p->andar_atual);

    for (int onda = 1; onda <= total_ondas && p->vida > 0; onda++) {
        Inimigo ini = gerar_inimigo(p->andar_atual, onda);

        limpar_tela();
        if (p->andar_atual == 5) {
            printf(COR_ROXO "=== SALÃO DO TRONO - ANDAR FINAL ===\n\n" COR_RESET);
            printf(COR_ROXO "O ar fica pesado... %s ergue sua espada flamejante!\n" COR_RESET, ini.nome);
        } else {
            printf("=== ANDAR %d DA FORTALEZA DE CHASS (INIMIGO %d/%d) ===\n\n",
                   p->andar_atual, onda, total_ondas);
            if (onda == 1) {
                printf("Das sombras surge um " COR_VERMELHO "%s" COR_RESET "!\n", ini.nome);
            } else {
                printf("Antes que você possa descansar, um " COR_VERMELHO "%s" COR_RESET " bloqueia a passagem!\n",
                       ini.nome);
            }
        }
        pausar_enter();

        while (p->vida > 0 && ini.vida > 0) {
            int defendendo = 0;
            int atq_jogador = ataque_total(p);
            int def_jogador = defesa_total(p);
            int red_crit = reducao_margem_critico(p);
            int crit_min = 20 - red_crit;
            if (crit_min < 12) crit_min = 12;

            int crit_cavalaria = 15 - red_crit;
            if (crit_cavalaria < 10) crit_cavalaria = 10;

            int quebra_def = bonus_quebra_defesa(p);
            int def_ini_efetiva = ini.defesa - quebra_def;
            if (def_ini_efetiva < 0) def_ini_efetiva = 0;

            limpar_tela();
            exibir_status(p);
            exibir_status_inimigo(ini, onda, total_ondas);

            printf("Sua vez! Escolha uma ação:\n");
            if (crit_min < 20) {
                printf("1 - Ataque Básico (Rola d20: 1 = Falha | " COR_AMARELO "%d+ = Crítico 2x" COR_RESET ")\n", crit_min);
            } else {
                printf("1 - Ataque Básico (Rola d20: 1 = Falha | 20 = Crítico 2x)\n");
            }
            printf("2 - " COR_CIANO "Habilidade Especial" COR_RESET " (Custo: 15 Energia | Rola d20)\n");
            printf("3 - " COR_VERDE "Defender" COR_RESET " (Dobra defesa no turno e recupera +15 Energia)\n");
            printf("4 - " COR_VERDE "Usar Poção de Cura" COR_RESET " (+40 HP)\n");
            printf("Ação: ");
            int acao = ler_opcao();

            printf("\n");

            if (acao == 1) {
                int dado = rolar_d20(p->nome);

                if (dado == 1) {
                    printf(COR_VERMELHO "[FALHA CRÍTICA!] %s tropeçou e errou o golpe!\n" COR_RESET, p->nome);
                } else {
                    int dano = atq_jogador - def_ini_efetiva;
                    if (dano < 3) dano = 3;

                    if (dado >= crit_min) {
                        dano *= 2;
                        printf(COR_AMARELO "[ACERTO CRÍTICO!] Golpe devastador causa %d de dano!\n" COR_RESET, dano);
                    } else {
                        printf("%s acertou %s e causou %d de dano!\n", p->nome, ini.nome, dano);
                    }
                    if (quebra_def > 0 && ini.defesa > 0) {
                        printf(COR_ROXO "  [Passiva - Quebra de Defesa] Ignorou %d de DEF do inimigo!\n" COR_RESET,
                               ini.defesa - def_ini_efetiva);
                    }
                    ini.vida -= dano;
                    aplicar_roubo_vida(p, dano);
                }

            } else if (acao == 2) {
                if (p->energia >= 15) {
                    p->energia -= 15;
                    int dado = rolar_d20(p->nome);

                    if (dado == 1) {
                        printf(COR_VERMELHO "[FALHA CRÍTICA!] A habilidade falhou e você perdeu a energia!\n" COR_RESET);
                    } else if (p->classe == 1) {
                        int dano = atq_jogador + def_jogador + 8;
                        if (dado >= crit_min) {
                            dano *= 2;
                            printf(COR_AMARELO "[IMPACTO DE MURALHA - CRÍTICO!] %s causa %d de dano!\n" COR_RESET,
                                   p->nome, dano);
                        } else {
                            printf(COR_CIANO "[IMPACTO DE MURALHA] %s causa %d de dano!\n" COR_RESET,
                                   p->nome, dano);
                        }
                        ini.vida -= dano;
                        aplicar_roubo_vida(p, dano);

                    } else if (p->classe == 2) {
                        int dano = atq_jogador + 10;
                        int cura = 15;
                        if (dado >= crit_min) {
                            dano *= 2;
                            cura *= 2;
                            printf(COR_AMARELO "[JULGAMENTO SAGRADO - CRÍTICO!] Causa %d de dano e cura %d HP!\n" COR_RESET,
                                   dano, cura);
                        } else {
                            printf(COR_CIANO "[JULGAMENTO SAGRADO] Causa %d de dano e " COR_VERDE "cura %d HP!\n" COR_RESET,
                                   dano, cura);
                        }
                        ini.vida -= dano;
                        p->vida += cura;
                        if (p->vida > p->vida_max) p->vida = p->vida_max;
                        aplicar_roubo_vida(p, dano);

                    } else if (p->classe == 3) {
                        int dano = (atq_jogador + 6) - (def_ini_efetiva / 2);
                        if (dano < 4) dano = 4;
                        if (dado >= crit_cavalaria) {
                            dano *= 2;
                            printf(COR_AMARELO "[CARGA DE LANÇA - CRÍTICO!] Golpe certeiro causa %d de dano!\n" COR_RESET,
                                   dano);
                        } else {
                            printf(COR_CIANO "[CARGA DE LANÇA] Investida rápida causa %d de dano!\n" COR_RESET,
                                   dano);
                        }
                        ini.vida -= dano;
                        aplicar_roubo_vida(p, dano);

                    } else {
                        defendendo = 1;
                        int dano = atq_jogador + 6;
                        if (dado >= crit_min) {
                            dano *= 2;
                            printf(COR_AMARELO "[XEQUE-MATE - CRÍTICO!] Golpe soberano ignora defesa, causa %d de dano e dobra sua defesa!\n" COR_RESET,
                                   dano);
                        } else {
                            printf(COR_ROXO "[XEQUE-MATE] Golpe soberano ignora defesa, causa %d de dano e dobra sua defesa!\n" COR_RESET,
                                   dano);
                        }
                        ini.vida -= dano;
                        aplicar_roubo_vida(p, dano);
                    }
                } else {
                    printf(COR_VERMELHO "Energia insuficiente! Você hesitou e perdeu o turno.\n" COR_RESET);
                }

            } else if (acao == 3) {
                defendendo = 1;
                p->energia += 15;
                if (p->energia > p->energia_max) p->energia = p->energia_max;
                printf(COR_VERDE "%s ergueu a guarda e recuperou 15 de Energia!\n" COR_RESET, p->nome);

            } else if (acao == 4) {
                if (p->pocoes > 0) {
                    p->pocoes--;
                    p->vida += 40;
                    if (p->vida > p->vida_max) p->vida = p->vida_max;
                    printf(COR_VERDE "%s bebeu uma poção e recuperou +40 HP!\n" COR_RESET, p->nome);
                } else {
                    printf(COR_VERMELHO "Você não tem poções! Perdeu o turno procurando na bolsa.\n" COR_RESET);
                }

            } else {
                printf(COR_VERMELHO "Comando inválido! Você ficou exposto e perdeu o turno.\n" COR_RESET);
            }

            /* Turno do inimigo */
            if (ini.vida > 0) {
                printf("\n");
                pausar(600);
                int dado_ini = rolar_d20(ini.nome);

                if (dado_ini == 1) {
                    printf(COR_VERDE "[FALHA CRÍTICA!] %s errou o ataque!\n" COR_RESET, ini.nome);
                } else {
                    int defesa_efetiva = defendendo ? (def_jogador * 2) : def_jogador;
                    int dano_ini = ini.ataque - defesa_efetiva;
                    if (dano_ini < 2) dano_ini = 2;

                    if (dado_ini == 20) {
                        dano_ini *= 2;
                        printf(COR_VERMELHO "[CRÍTICO DO INIMIGO!] %s acertou em cheio e causou %d de dano!\n" COR_RESET,
                               ini.nome, dano_ini);
                    } else {
                        printf(COR_VERMELHO "%s contra-atacou e causou %d de dano!\n" COR_RESET,
                               ini.nome, dano_ini);
                    }
                    p->vida -= dano_ini;

                    /* Passiva de Espinhos */
                    int espinhos = bonus_espinhos(p);
                    if (espinhos > 0 && p->vida > 0) {
                        ini.vida -= espinhos;
                        printf(COR_CIANO "  [Passiva - Espinhos] Sua armadura refletiu %d de dano em %s!\n" COR_RESET,
                               espinhos, ini.nome);
                    }
                }
            }

            /* Passivas de regeneração ao fim do turno */
            if (p->vida > 0 && ini.vida > 0) {
                int reg_hp = bonus_regen_vida(p);
                int reg_en = bonus_regen_energia(p);

                if (reg_hp > 0 && p->vida < p->vida_max) {
                    int antes = p->vida;
                    p->vida += reg_hp;
                    if (p->vida > p->vida_max) p->vida = p->vida_max;
                    printf(COR_VERDE "  [Passiva - Regeneração] +%d HP recuperados ao fim do turno!\n" COR_RESET,
                           p->vida - antes);
                }
                if (reg_en > 0 && p->energia < p->energia_max) {
                    int antes = p->energia;
                    p->energia += reg_en;
                    if (p->energia > p->energia_max) p->energia = p->energia_max;
                    printf(COR_CIANO "  [Passiva - Fluxo Arcano] +%d Energia recuperados ao fim do turno!\n" COR_RESET,
                           p->energia - antes);
                }
            }

            pausar_enter();
        }

        limpar_tela();
        if (p->vida > 0) {
            p->ouro += ini.recompensa_ouro;

            // Atualiza a sala derrotada no tabuleiro 5x5
            if (p->andar_atual == 5) {
                tabuleiro[4][2] = 'X';
            } else {
                tabuleiro[p->andar_atual - 1][onda] = 'X';
            }

            if (onda < total_ondas) {
                printf(COR_VERDE "=== INIMIGO %d/%d DERROTADO! ===\n\n" COR_RESET, onda, total_ondas);
            } else {
                printf(COR_VERDE "=== ANDAR %d CONCLUÍDO! ===\n\n" COR_RESET, p->andar_atual);
            }
            printf("Você derrotou %s e saqueou " COR_AMARELO "%d moedas de ouro" COR_RESET "!\n",
                   ini.nome, ini.recompensa_ouro);
            ganhar_xp(p, ini.recompensa_xp);

            tentar_drop_inimigo(p, p->andar_atual, ini.nome);
            pausar_enter();
        } else {
            printf(COR_VERMELHO "=== VOCÊ CAIU EM COMBATE ===\n\n" COR_RESET);
            printf("%s foi derrotado por %s no %dº andar...\n",
                   p->nome, ini.nome, p->andar_atual);
            pausar_enter();
            return;
        }
    }

    if (p->vida > 0) {
        p->andar_atual++;
    }
}

/* ============================================================================
 * LOJA DO FERREIRO, CATÁLOGO DE EQUIPAMENTOS E VENDA
 * ============================================================================ */
void loja_equipamentos(Personagem *p) {
    int op = -1;

    while (op != 0) {
        limpar_tela();
        exibir_status(p);

        printf(COR_AMARELO "\n=== CATÁLOGO DE ARMAS E ARMADURAS ===\n" COR_RESET);
        for (int i = 0; i < TOTAL_CATALOGO; i++) {
            Equipamento item = CATALOGO_LOJA[i];
            printf("%d - %-24s [%-8s] (+%2d ATQ, +%d DEF) - " COR_AMARELO "%3d Ouro" COR_RESET,
                   i + 1, item.nome, nome_tipo_equipamento(item.tipo),
                   item.bonus_atq, item.bonus_def, item.preco);

            if (ja_possui_equipamento(p, item.id)) {
                printf(" " COR_VERDE "[NA MOCHILA]" COR_RESET);
            }
            printf("\n");
        }

        printf("\nEscolha o equipamento para comprar (0 para voltar): ");
        op = ler_opcao();

        if (op == 0) {
            break;
        } else if (op >= 1 && op <= TOTAL_CATALOGO) {
            Equipamento escolhido = CATALOGO_LOJA[op - 1];

            if (ja_possui_equipamento(p, escolhido.id)) {
                printf(COR_AMARELO "\nVocê já possui %s na mochila!\n" COR_RESET, escolhido.nome);
                pausar(1200);
            } else if (p->qtd_itens >= MAX_INVENTARIO) {
                printf(COR_VERMELHO "\nSua mochila está cheia (%d/%d)! Venda algum item antes.\n" COR_RESET,
                       p->qtd_itens, MAX_INVENTARIO);
                pausar(1400);
            } else if (p->ouro < escolhido.preco) {
                printf(COR_VERMELHO "\nOuro insuficiente! Você precisa de %d moedas.\n" COR_RESET,
                       escolhido.preco);
                pausar(1200);
            } else {
                p->ouro -= escolhido.preco;
                int novo_idx = p->qtd_itens;
                p->inventario[novo_idx] = escolhido;
                p->qtd_itens++;

                printf(COR_VERDE "\nVocê comprou %s!\n" COR_RESET, escolhido.nome);
                printf("Deseja equipar agora? (1 - Sim | 2 - Não): ");
                int equipar = ler_opcao();

                if (equipar == 1) {
                    if (escolhido.tipo == TIPO_ARMA) {
                        p->arma_equipada = novo_idx;
                    } else {
                        p->armadura_equipada = novo_idx;
                    }
                    printf(COR_CIANO "%s equipado com sucesso!\n" COR_RESET, escolhido.nome);
                } else {
                    printf("Item guardado na mochila.\n");
                }
                pausar(1200);
            }
        } else {
            printf(COR_VERMELHO "\nOpção inválida!\n" COR_RESET);
            pausar(1000);
        }
    }
}

void vender_equipamentos(Personagem *p) {
    int op = -1;

    while (op != 0) {
        limpar_tela();
        exibir_status(p);

        printf(COR_AMARELO "\n=== VENDER EQUIPAMENTOS (50%% DO VALOR) ===\n" COR_RESET);
        if (p->qtd_itens == 0) {
            printf("Você não possui equipamentos na mochila para vender.\n");
            pausar_enter();
            return;
        }

        for (int i = 0; i < p->qtd_itens; i++) {
            Equipamento item = p->inventario[i];
            int valor_venda = item.preco / 2;
            int equipado = (i == p->arma_equipada || i == p->armadura_equipada);
            const char *cor = cor_raridade(item.raridade);

            printf("%d - %s%-26s" COR_RESET " %s[%-8s]" COR_RESET " -> Vender por "
                   COR_AMARELO "%3d Ouro" COR_RESET,
                   i + 1, cor, item.nome, cor, nome_raridade(item.raridade), valor_venda);
            if (equipado) {
                printf(" " COR_VERDE "[EQUIPADO]" COR_RESET);
            }
            printf("\n");
        }

        printf("\nEscolha o item para vender (0 para voltar): ");
        op = ler_opcao();

        if (op == 0) {
            break;
        } else if (op >= 1 && op <= p->qtd_itens) {
            int idx = op - 1;
            int valor_venda = p->inventario[idx].preco / 2;
            char nome_vendido[45];
            strcpy(nome_vendido, p->inventario[idx].nome);

            for (int i = idx; i < p->qtd_itens - 1; i++) {
                p->inventario[i] = p->inventario[i + 1];
            }
            p->qtd_itens--;

            if (p->arma_equipada == idx) {
                p->arma_equipada = -1;
            } else if (p->arma_equipada > idx) {
                p->arma_equipada--;
            }

            if (p->armadura_equipada == idx) {
                p->armadura_equipada = -1;
            } else if (p->armadura_equipada > idx) {
                p->armadura_equipada--;
            }

            p->ouro += valor_venda;
            printf(COR_VERDE "\nVocê vendeu %s por %d moedas de ouro!\n" COR_RESET,
                   nome_vendido, valor_venda);
            pausar(1200);
        } else {
            printf(COR_VERMELHO "\nOpção inválida!\n" COR_RESET);
            pausar(1000);
        }
    }
}

void loja(Personagem *p) {
    int op = 0;

    while (op != 7) {
        limpar_tela();
        exibir_status(p);

        printf(COR_AMARELO "\n=== FERREIRO E ALQUIMISTA ===\n" COR_RESET);
        printf("1 - Comprar Poção de Cura (+1 Poção)             - " COR_AMARELO "20 Ouro\n" COR_RESET);
        printf("2 - Afiar Arma (+3 Ataque base permanente)       - " COR_AMARELO "35 Ouro\n" COR_RESET);
        printf("3 - Reforçar Armadura (+2 Defesa base permanente)- " COR_AMARELO "35 Ouro\n" COR_RESET);
        printf("4 - Elixir Vital (+20 HP Máximo permanente)      - " COR_AMARELO "40 Ouro\n" COR_RESET);
        printf("5 - " COR_CIANO "Comprar Armas e Armaduras (Catálogo)\n" COR_RESET);
        printf("6 - Vender Equipamentos da Mochila\n");
        printf("7 - Voltar para a Vila\n");
        printf("Escolha: ");
        op = ler_opcao();

        switch (op) {
            case 1:
                if (p->ouro >= 20) {
                    p->ouro -= 20;
                    p->pocoes++;
                    printf(COR_VERDE "\nVocê comprou uma Poção de Cura!\n" COR_RESET);
                } else {
                    printf(COR_VERMELHO "\nOuro insuficiente!\n" COR_RESET);
                }
                pausar(1200);
                break;

            case 2:
                if (p->ouro >= 35) {
                    p->ouro -= 35;
                    p->ataque += 3;
                    printf(COR_VERDE "\nSua técnica ofensiva foi aprimorada (+3 ATQ base)!\n" COR_RESET);
                } else {
                    printf(COR_VERMELHO "\nOuro insuficiente!\n" COR_RESET);
                }
                pausar(1200);
                break;

            case 3:
                if (p->ouro >= 35) {
                    p->ouro -= 35;
                    p->defesa += 2;
                    printf(COR_VERDE "\nSua postura defensiva foi reforçada (+2 DEF base)!\n" COR_RESET);
                } else {
                    printf(COR_VERMELHO "\nOuro insuficiente!\n" COR_RESET);
                }
                pausar(1200);
                break;

            case 4:
                if (p->ouro >= 40) {
                    p->ouro -= 40;
                    p->vida_max += 20;
                    p->vida += 20;
                    printf(COR_VERDE "\nVocê bebeu o elixir e sua vitalidade aumentou (+20 HP Máx)!\n" COR_RESET);
                } else {
                    printf(COR_VERMELHO "\nOuro insuficiente!\n" COR_RESET);
                }
                pausar(1200);
                break;

            case 5:
                loja_equipamentos(p);
                break;

            case 6:
                vender_equipamentos(p);
                break;

            case 7:
                break;

            default:
                printf(COR_VERMELHO "\nOpção inválida!\n" COR_RESET);
                pausar(1000);
                break;
        }
    }
}

/* ============================================================================
 * VILA BASE (HUB CENTRAL DO JOGO)
 * ============================================================================ */
void vila_base(Personagem *p) {
    char tabuleiro[TOTAL_ANDARES][SALAS_ANDAR];
    inicializar_tabuleiro(tabuleiro);

    int op = 0;

    while (op != 5 && p->vida > 0 && p->andar_atual <= TOTAL_ANDARES) {
        limpar_tela();
        exibir_status(p);
        exibir_tabuleiro(tabuleiro, p->andar_atual);

        printf("\n=== VILA DE PEDRABRANCA ===\n");
        printf("1 - Entrar na Masmorra (Andar %d)\n", p->andar_atual);
        printf("2 - Taverna (Descansar - recupera HP e Energia por " COR_AMARELO "15 de ouro" COR_RESET ")\n");
        printf("3 - Ferreiro e Alquimista (Poções, melhorias e equipamentos)\n");
        printf("4 - " COR_CIANO "Inventário e Equipamentos" COR_RESET " (%d/%d itens)\n",
               p->qtd_itens, MAX_INVENTARIO);
        printf("5 - Voltar ao Menu Principal\n");
        printf("Escolha: ");
        op = ler_opcao();

        switch (op) {
            case 1:
                evento_exploracao(p, tabuleiro);
                batalha(p, tabuleiro);
                break;

            case 2:
                if (p->ouro >= 15) {
                    p->ouro -= 15;
                    p->vida = p->vida_max;
                    p->energia = p->energia_max;
                    printf(COR_VERDE "\nVocê descansou na taverna e recuperou todas as forças!\n" COR_RESET);
                } else {
                    printf(COR_VERMELHO "\nOuro insuficiente! Você precisa de 15 moedas.\n" COR_RESET);
                }
                pausar(1500);
                break;

            case 3:
                loja(p);
                break;

            case 4:
                gerenciar_inventario(p);
                break;

            case 5:
                break;

            default:
                printf(COR_VERMELHO "\nOpção inválida!\n" COR_RESET);
                pausar(1000);
                break;
        }
    }

    if (p->vida > 0 && p->andar_atual > TOTAL_ANDARES) {
        limpar_tela();
        exibir_tabuleiro(tabuleiro, p->andar_atual);
        printf(COR_AMARELO "\n************************************************************\n");
        printf("*                   VITÓRIA SUPREMA!                       *\n");
        printf("************************************************************\n\n" COR_RESET);
        printf("O Lorde das Cinzas caiu diante de " COR_CIANO "%s" COR_RESET " (Nível %d), herói %s %s!\n",
               p->nome, p->nivel, artigo_classe(p->classe), nome_classe(p->classe));
        printf(COR_VERDE "A luz voltou a brilhar sobre o reino de Chass.\n" COR_RESET);
        pausar_enter();
    }
}

/* ============================================================================
 * MENU PRINCIPAL E FUNÇÃO MAIN
 * ============================================================================ */
int menu_principal(int *acess) {
    if (*acess == 1) {
        printf(COR_AMARELO "___________________________________________\n");
        printf("|               Bem-Vindo                 |\n");
        printf("|           Esse é o RPG Chass !!!        |\n");
        printf("|_________________________________________|\n" COR_RESET);
        pausar(2000);
        limpar_tela();
        *acess = 0;
    }

    printf(COR_CIANO "=== MENU PRINCIPAL ===\n" COR_RESET);
    printf("1 - Novo Jogo\n");
    printf("2 - História\n");
    printf("3 - Créditos\n");
    printf("4 - Sair\n");
    printf("Escolha: ");
    return ler_opcao();
}

int main(void) {
    setlocale(LC_ALL, "pt_BR.UTF-8");
    srand((unsigned int)time(NULL));

#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut != INVALID_HANDLE_VALUE) {
        DWORD dwMode = 0;
        if (GetConsoleMode(hOut, &dwMode)) {
            SetConsoleMode(hOut, dwMode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
        }
    }
#endif

    int acess = 1;
    int opcao = 0;

    while (opcao != 4) {
        limpar_tela();
        opcao = menu_principal(&acess);

        switch (opcao) {
            case 1: {
                Personagem jogador = criar_personagem();
                vila_base(&jogador);
                break;
            }
            case 2:
                limpar_tela();
                printf(COR_AMARELO "=== A HISTÓRIA DE CHASS ===\n\n" COR_RESET);
                printf("Há séculos, o Grande Tabuleiro de Chass mantinha o equilíbrio entre a luz e a\n");
                printf("sombra, protegido por quatro antigas ordens de cavaleiros:\n");
                printf(" - A muralha inabalável da " COR_CIANO "Torre" COR_RESET "\n");
                printf(" - A sabedoria e luz arcana do " COR_CIANO "Bispo" COR_RESET "\n");
                printf(" - A investida implacável da " COR_CIANO "Cavalaria" COR_RESET "\n");
                printf(" - A soberania tática da " COR_ROXO "Rainha" COR_RESET "\n\n");
                printf("Tudo mudou quando o temido " COR_ROXO "Lorde das Cinzas" COR_RESET " despertou nas profundezas da\n");
                printf("Fortaleza Sombria, corrompendo seus guardiões e mergulhando os cinco salões\n");
                printf("subterrâneos em trevas.\n\n");
                printf("Encurralado no tabuleiro do destino, o " COR_AMARELO "Rei" COR_RESET " fez seu último e mais ousado\n");
                printf("movimento: lançou seus mais nobres guerreiros ao campo de batalha para\n");
                printf("impedir o xeque-mate das sombras.\n\n");
                printf("Partindo da resistente " COR_VERDE "Vila de Pedrabranca" COR_RESET ", você é o campeão escolhido\n");
                printf("para atravessar cada andar da masmorra, reivindicar relíquias perdidas,\n");
                printf("derrotar o Lorde das Cinzas e dar o " COR_AMARELO "Xeque-Mate" COR_RESET " definitivo pela paz do reino!\n");
                pausar_enter();
                break;

            case 3:
                limpar_tela();
                printf(COR_AMARELO "=== CRÉDITOS ===\n\n" COR_RESET);
                printf("Jogo:             " COR_CIANO "RPG Chass\n" COR_RESET);
                printf("Desenvolvido por: " COR_VERDE "Arthur Lima De Assis\n" COR_RESET);
                printf("Linguagem:        C (Terminal / ANSI)\n");
                printf("Sistemas:         Combate d20, Classes, Loja e Drops com Passivas\n\n");
                printf(COR_AMARELO "============================================================\n" COR_RESET);
                printf(COR_ROXO "          \"Foi difícil, espero que GOSTEM!!!\"\n" COR_RESET);
                printf(COR_AMARELO "============================================================\n" COR_RESET);
                pausar_enter();
                break;

            case 4:
                printf(COR_VERDE "\nObrigado por jogar!!!\n" COR_RESET);
                break;

            default:
                printf(COR_VERMELHO "\nOpção inválida!\n" COR_RESET);
                pausar(1000);
                break;
        }
    }

    return 0;
}
