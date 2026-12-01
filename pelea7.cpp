// ============================================================================
//  STREET FIGHTER DEMAKE v7 - MiniWin + ZinjaI (un solo archivo .cpp)
//
//  NOVEDADES v7
//   - MODO PRACTICA: muñeco configurable (quieto, guardia de pie/agachado, salta, ataca),
//     energía infinita, nadie muere y se muestra el daño del último combo. F3 / F4.
//   - GUARDADO EN ARCHIVO (street_fighter.dat, junto al juego): sonido, dificultad, controles,
//     mando y el MEJOR TIEMPO del arcade de cada personaje.
//   - CONTROLES: menú para redefinir las teclas de los dos jugadores + soporte de MANDO
//     (Xbox/XInput y joysticks genéricos). El mando no necesita librerías extra.
//   - PULIDO DEL COMBATE: quien cae derribado se levanta invulnerable; paso rápido hacia
//     atrás con doble toque; los proyectiles chocan entre sí; los combos largos hacen menos
//     daño (tope 45% de la vida); 3 escenarios nuevos (arena, bambú y laboratorio).
//
//  NOVEDADES v6: controles a los lados, ataques aéreos/agachados, agarre, tiempo fijo, personalidad.
//  NOVEDADES v5: energía y especiales, pausa, ayuda, foco de ventana.
//  NOVEDADES v4: bloqueo, efectos, rondas, modo arcade, sonido.
//  NOVEDADES v3: combos, 9 personajes, habilidades, tarjetas kpop.
//
//  CONTROLES POR DEFECTO (se pueden cambiar en el menú CONTROLES)
//   Jugador 1: Flechas (mover/agacharse/saltar)  J golpe  K patada  L especial  U agarre
//   Jugador 2: A D (mover) S (agacharse) W (saltar)  F golpe  G patada  H especial  T agarre
//   Mando: cruceta/palanca, X golpe, A patada, Y especial, B agarre, START pausa.
//   BLOQUEO: mantén ATRAS.  2 toques ATRAS: paso rápido.  COMBO: encadena golpe/patada al conectar.
//   AGACHADO + golpe/patada = golpe rápido / barrido.   EN EL AIRE: golpe o patada aérea.
//   P = pausa   M = sonido   F1 = hitboxes   F2 = FPS   F3/F4 = práctica   ESC = pausa / volver
//
//  Enlazado en ZinjaI:  -lgdi32
// ============================================================================
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>     // solo para GetAsyncKeyState
#include "miniwin.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <ctime>
#include <string>
using namespace miniwin;
using namespace std;

// ============================================================================
// 0. COMPATIBILIDAD: gráficos (MiniWin) y teclado
// ============================================================================
struct Color { int r, g, b; };

int g_ox = 0, g_oy = 0;           // desplazamiento global del dibujo (temblor de pantalla)
bool g_dibujo_activo = true;      // false = "paso sin dibujar" (lo usa el tiempo fijo para ir más rápido)

void gfx_color(const Color& c) { if (g_dibujo_activo) color_rgb(c.r, c.g, c.b); }

void gfx_rect_lleno(int x1, int y1, int x2, int y2) {
    if (!g_dibujo_activo) return;
    x1 += g_ox; x2 += g_ox; y1 += g_oy; y2 += g_oy;
    if (x1 > x2) { int a = x1; x1 = x2; x2 = a; }
    if (y1 > y2) { int a = y1; y1 = y2; y2 = a; }
    rectangulo_lleno(x1, y1, x2, y2);
}
void gfx_rect(int x1, int y1, int x2, int y2) {
    if (!g_dibujo_activo) return;
    x1 += g_ox; x2 += g_ox; y1 += g_oy; y2 += g_oy;
    if (x1 > x2) { int a = x1; x1 = x2; x2 = a; }
    if (y1 > y2) { int a = y1; y1 = y2; y2 = a; }
    rectangulo(x1, y1, x2, y2);
}
void gfx_circ_lleno(int x, int y, int r) { if (g_dibujo_activo) circulo_lleno(x + g_ox, y + g_oy, r); }
void gfx_circ(int x, int y, int r) { if (g_dibujo_activo) circulo(x + g_ox, y + g_oy, r); }
void gfx_linea(int x1, int y1, int x2, int y2) {
    if (g_dibujo_activo) linea(x1 + g_ox, y1 + g_oy, x2 + g_ox, y2 + g_oy);
}
void gfx_texto(int x, int y, const string& s) { if (g_dibujo_activo) texto(x + g_ox, y + g_oy, s); }

// Reloj de alta precisión (en milisegundos) para el tiempo fijo del juego
double ahora_ms() {
    static double frecuencia = 0.0;
    if (frecuencia == 0.0) {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        frecuencia = (double)f.QuadPart;
    }
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return 1000.0 * (double)c.QuadPart / frecuencia;
}

const int TK_IZQ = 0x25, TK_ARR = 0x26, TK_DER = 0x27, TK_ABA = 0x28;
const int TK_ENTER = 0x0D, TK_ESC = 0x1B, TK_F1 = 0x70, TK_F2 = 0x71, TK_F3 = 0x72, TK_F4 = 0x73;

bool g_actual[256];
bool g_previa[256];

// FOCO: el teclado solo se lee si la ventana del juego (de este proceso) está al frente.
// Si por algún motivo falla en tu equipo, pon SOLO_CON_FOCO en false.
const bool SOLO_CON_FOCO = true;
bool g_foco = true;

bool ventana_activa() {
    if (!SOLO_CON_FOCO) return true;
    HWND h = GetForegroundWindow();
    if (!h) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    return pid == GetCurrentProcessId();
}

void leer_teclado() {
    g_foco = ventana_activa();
    for (int vk = 0; vk < 256; vk++) {
        g_previa[vk] = g_actual[vk];
        g_actual[vk] = g_foco && ((GetAsyncKeyState(vk) & 0x8000) != 0);   // sin foco: nada se "presiona"
    }
}
bool pulsada(int vk) { return g_actual[vk]; }
bool nueva(int vk)   { return g_actual[vk] && !g_previa[vk]; }

// ============================================================================
// 1. CONSTANTES DEL JUEGO
// ============================================================================
const int   ANCHO_VENTANA = 800;
const int   ALTO_VENTANA  = 450;
const int   SUELO_Y       = 380;
const int   RETARDO_MS    = 20;      // espera(20) => ~50 FPS

const float GRAVEDAD      = 1.0f;
const float V_SALTO       = -17.0f;
const float VEL_CAMINAR   = 4.0f;

const int   ANCHO_CUERPO  = 40;
const int   ALTO_PIE      = 110;
const int   ALTO_AGACHADO = 60;
const int   RADIO_CABEZA  = 12;

const int   FRAMES_HIT    = 14;
const int   FRAMES_RECUP  = 6;
const int   BUFFER_ACCION = 5;       // frames que se "recuerda" una tecla presionada

// --- Combos ---
const float KB_NORMAL     = 5.0f;    // empuje de un golpe normal
const float KB_REMATE     = 12.0f;   // empuje del tercer golpe de un combo
const float LUNGE         = 4.0f;    // avance (px/frame) al encadenar, para no quedarse corto
const float MULT_COMBO[3] = { 1.0f, 1.15f, 1.5f };   // multiplicador de daño por paso
const char* NOMBRES_COMBO[8] = {     // índice = Z/X/Z/X... (Z=0, X=1) en binario
    "TRIPLE GOLPE", "REMATE", "RELAMPAGO", "DOBLE PATADA",
    "ASALTO", "TORNADO", "MARTILLO", "TRIPLE PATADA"
};

// --- Habilidades ---
const float FURIA_FUERZA  = 1.5f;    // Mafe enfurecida: +50% de daño
const float FURIA_VEL     = 1.15f;   //                  +15% de velocidad
const int   REGEN_ESPERA  = 60;      // El Profe: frames sin recibir daño antes de curarse
const int   REGEN_CADA    = 12;      //           1 punto de vida cada 12 frames (~4 por segundo)
const int   MAX_TARJETAS  = 8;
const float VEL_TARJETA   = 9.0f;

// --- Quién es la CPU ---
const bool  PROFE_SOLO_CPU = true;   // true: en 1 jugador la CPU siempre es El Profe (no seleccionable)
const int   ID_PROFE       = 8;

// --- Rondas, tiempo, bloqueo y modo arcade ---
const int   RONDAS_PARA_GANAR = 2;   // mejor de 3
const int   TIEMPO_RONDA_SEG  = 60;
const int   FPS_JUEGO         = 50;  // ~1000 ms / RETARDO_MS (el cronómetro cuenta frames)
const int   FRAMES_BLOCK      = 8;   // aturdimiento al bloquear un golpe
const int   ARCADE_RIVALES    = 4;   // rivales antes del jefe final (El Profe)
const int   ARCADE_CONTINUES  = 2;

// --- Energía y especiales ---
const int   ENERGIA_MAX       = 100;
const int   ENERGIA_INICIAL   = 20;   // cada ronda empieza con un poco de energía

// --- Tiempo fijo: la lógica avanza a FPS_JUEGO pasos por segundo ---
const double PASO_MS            = 1000.0 / FPS_JUEGO;   // 20 ms por paso
const int    MAX_PASOS_SEGUIDOS = 5;                    // máximo de pasos que se recuperan de golpe

// --- Pulido del combate (v7) ---
const int   FRAMES_LEVANTAR        = 24;    // tiempo que tarda en levantarse (invulnerable) tras caer derribado
const int   FRAMES_RETROCESO       = 16;    // duración del paso rápido hacia atrás
const int   FRAMES_INVUL_RETROCESO = 6;     // frames invulnerables al inicio del paso atrás
const int   DOBLE_TOQUE            = 14;    // frames para el segundo toque de la flecha de atrás
const int   COMBO_TOPE_PORC        = 45;    // un combo no puede quitar más de este % de la vida máxima
const float COMBO_ESCALA           = 0.10f; // cada golpe seguido hace un 10% menos de daño (mínimo 50%)

// ============================================================================
// 2. TIPOS DE DATOS
// ============================================================================
enum Estado { IDLE, WALKING, DUCKING, JUMPING, PUNCHING, KICKING, SHOOTING, HIT, RECOVERY,
              BLOCKING, KO, ESPECIAL, AGARRE, VICTORIA, LEVANTARSE, RETROCESO };
enum EstiloPelo { PELO_FLEQUILLO, PELO_CRESPO, PELO_ONDULADO, PELO_CORTO,
                  PELO_COLETA, PELO_LARGO, PELO_CRESTA };
enum Traje { TRAJE_NORMAL, TRAJE_KARATE };
enum Habilidad { HAB_NINGUNA, HAB_FURIA, HAB_REGENERA };       // habilidades pasivas
// Especiales (tecla C / H): cuestan energía. Cada personaje tiene uno.
enum EspTipo { ESP_NINGUNO, ESP_UPPERCUT, ESP_TORNADO, ESP_ONDA, ESP_EMBESTIDA, ESP_TARJETAS,
               ESP_VOLADORA, ESP_ESTOCADA, ESP_BUFF_FURIA, ESP_BUFF_CURA, ESP_TOTAL };
// Poses de victoria (una por personaje)
enum PoseVictoria { POSE_ARRIBA, POSE_CADERA, POSE_FLEX, POSE_CRUZADOS, POSE_CORAZONES,
                    POSE_PUNO, POSE_GAFAS, POSE_DEDO };

struct Rect { float x1, y1, x2, y2; };
struct Paleta { Color pelo, piel, camisa, pantalon, zapato, barba, detalle; };

struct DatosAtaque { int duracion, frame_ini, frame_fin, dano, alcance, alt_min, alt_max; bool bajo; };
// "bajo" = ataque bajo: solo se bloquea AGACHADO. Los demás son altos: se bloquean DE PIE.
//                                        dur ini fin dmg alc  hmin hmax bajo
const DatosAtaque ATQ_PUNO     = {          14,  4,  8,  8, 45,  70,  86, false };  // altura del pecho
const DatosAtaque ATQ_PATADA   = {          18,  6, 11, 12, 54,  18,  40, true  };  // patada baja
const DatosAtaque ATQ_DIAGONAL = {          20,  7, 12, 13, 60,  50,  98, false };  // alta, alcanza al agachado
const DatosAtaque ATQ_TARJETA  = {          18,  6,  8,  0,  0,   0,   0, false };  // lanzar tarjeta / onda
const DatosAtaque ATQ_ONDA     = {          18,  6,  8, 11,  0,   0,  28, true  };  // onda sísmica: ataque bajo

// Movimientos nuevos (v6)
//                                         dur ini fin dmg alc hmin hmax bajo
const DatosAtaque ATQ_PUNO_AG   = {         12,  3,  6,  6, 38,  20,  70, false };  // golpe agachado: rápido
const DatosAtaque ATQ_BARRIDO   = {         24,  6, 11,  9, 56,   0,  22, true  };  // barrido: pega al ras del piso y derriba
const DatosAtaque ATQ_AIRE_PUNO = {         40,  2, 38,  7, 34,  10,  75, false };  // golpe aéreo (activo hasta aterrizar)
const DatosAtaque ATQ_AIRE_PAT  = {         40,  3, 38, 10, 42,   0,  55, false };  // patada aérea
const DatosAtaque ATQ_AGARRE    = {         24,  5,  8, 14, 28,  20,  95, false };  // agarre: corto, ignora la guardia

// Datos de los especiales (en el mismo orden que EspTipo).
// Los de proyectil (ONDA, TARJETAS) usan el estado SHOOTING; los de cuerpo a cuerpo y los
// buffs usan el estado ESPECIAL. En VOLADORA los frames activos duran mientras vuela.
//                                           dur ini fin dmg alc hmin hmax bajo
const DatosAtaque DATOS_ESP[ESP_TOTAL] = {
    /* NINGUNO    */ {  0,  0,  0,  0,  0,   0,   0, false },
    /* UPPERCUT   */ { 22,  5, 11, 15, 38,  20, 150, false },   // llega hasta el aire
    /* TORNADO    */ { 26,  5, 16, 11, 62,  15, 105, false },   // golpea a ambos lados
    /* ONDA       */ { 18,  6,  8, 11,  0,   0,  28, true  },
    /* EMBESTIDA  */ { 30,  8, 20, 14, 40,  10, 100, false },   // avanza con armadura
    /* TARJETAS   */ { 18,  6,  8,  6,  0,   0,   0, false },
    /* VOLADORA   */ { 60,  6, 58, 16, 50,   0,  55, false },   // patada en el aire
    /* ESTOCADA   */ { 24,  4, 14, 12, 58,  40,  95, false },   // embestida rápida y larga
    /* BUFF_FURIA */ { 30, 10, 10,  0,  0,   0,   0, false },
    /* BUFF_CURA  */ { 34, 10, 10,  0,  0,   0,   0, false }
};
const DatosAtaque& datos_esp(EspTipo e) { return DATOS_ESP[e]; }

// ---------------------------------------------------------------------------
// Personajes jugables. Edita esta tabla para cambiar colores y estadísticas.
//   barba: 0 ninguna, 1 media barba, 2 barba completa
//   bono_alcance: px extra en golpe y patada
// ---------------------------------------------------------------------------
struct DatosPersonaje {
    const char* nombre;
    Paleta pal;            // pelo, piel, camisa, pantalon, zapato, barba, detalle
    EstiloPelo pelo;
    int  barba;
    bool gafas, cejas;
    Traje traje;
    float vel, fuerza;
    int   vida;
    int   bono_alcance;
    bool  patada_diagonal;
    Habilidad hab;         // habilidad pasiva
    const char* rol;
    EspTipo esp;           // especial (tecla L / H)
    const char* esp_nombre;
    int   esp_costo;       // energía que gasta (de 100)
    PoseVictoria pose;     // pose al ganar
    const char* frase_entrada;     // lo que dice al empezar (máx. ~30 letras)
    const char* frase_victoria;    // lo que dice al ganar
};

const int NUM_PERSONAJES = 9;
const DatosPersonaje PERSONAJES[NUM_PERSONAJES] = {
    // 0 Juan Felipe: pelo negro con flequillo, delgado, piel clara, polo verde botella, baggy oscuro
    { "JUAN FELIPE",
      { {25,22,22}, {240,205,175}, {0,100,70}, {40,40,46}, {220,220,220}, {25,22,22}, {0,0,0} },
      PELO_FLEQUILLO, 0, false, false, TRAJE_NORMAL, 1.00f, 1.00f, 100, 0, false, HAB_NINGUNA,
      "EQUILIBRADO", ESP_UPPERCUT, "UPPERCUT", 50,
      POSE_ARRIBA, "LISTO PARA DEPURAR!", "COMPILO A LA PRIMERA!" },
    // 1 Sara: morena, pelo crespo
    { "SARA",
      { {35,22,18}, {150,100,70}, {120,60,160}, {35,55,100}, {235,235,235}, {35,22,18}, {0,0,0} },
      PELO_CRESPO, 0, false, false, TRAJE_NORMAL, 1.15f, 0.90f, 95, 0, false, HAB_NINGUNA,
      "RAPIDA", ESP_TORNADO, "TORNADO DE RIZOS", 50,
      POSE_CADERA, "VAMOS CON TODO!", "LOS RIZOS NO SE DOBLAN!" },
    // 2 Tomas Forero: pelo ondulado
    { "TOMAS",
      { {75,48,28}, {228,185,150}, {40,90,170}, {150,125,90}, {60,60,60}, {75,48,28}, {0,0,0} },
      PELO_ONDULADO, 0, false, false, TRAJE_NORMAL, 0.95f, 1.15f, 100, 0, false, HAB_NINGUNA,
      "FUERTE", ESP_ONDA, "ONDA SISMICA", 50,
      POSE_FLEX, "ESTO SE VA A SENTIR.", "UN GOLPE BASTO!" },
    // 3 Nelton: español, pelo corto y media barba
    { "NELTON",
      { {45,32,25}, {236,198,168}, {230,230,235}, {30,45,80}, {200,60,50}, {60,42,32}, {0,0,0} },
      PELO_CORTO, 1, false, false, TRAJE_NORMAL, 0.90f, 1.00f, 115, 0, false, HAB_NINGUNA,
      "RESISTENTE", ESP_EMBESTIDA, "EMBESTIDA DEL TORO", 60,
      POSE_PUNO, "VENGA, QUE EMPIEZA LA FIESTA!", "OLE! ASI SE TOREA!" },
    // 4 Isa-chan: rubia (mona), coleta con lazo, lanza tarjetas de kpop
    { "ISA-CHAN",
      { {238,200,90}, {240,205,175}, {245,150,190}, {50,50,70}, {250,250,250}, {238,200,90}, {255,90,150} },
      PELO_COLETA, 0, false, false, TRAJE_NORMAL, 1.05f, 0.90f, 95, 0, false, HAB_NINGUNA,
      "A DISTANCIA", ESP_TARJETAS, "TARJETAS KPOP", 25,
      POSE_CORAZONES, "PHOTOCARD LISTA... FUEGO!", "UN FAN MAS PARA MI!" },
    // 5 Andres: karateca, piel morena, patada diagonal, muy resistente
    { "ANDRES",
      { {20,18,18}, {120,80,55}, {245,245,245}, {245,245,245}, {120,80,55}, {20,18,18}, {200,35,35} },
      PELO_CORTO, 0, false, false, TRAJE_KARATE, 0.90f, 1.05f, 140, 0, true, HAB_NINGUNA,
      "KARATE: PATADA DIAG.", ESP_VOLADORA, "PATADA VOLADORA", 55,
      POSE_CRUZADOS, "EL KARATE ES CONSTANCIA.", "OSS! RESPETO Y DISCIPLINA." },
    // 6 Julian: gafas, piel clara, mas alcance y velocidad pero menos fornido
    { "JULIAN",
      { {60,40,28}, {245,215,190}, {110,120,135}, {35,45,80}, {230,230,230}, {60,40,28}, {0,0,0} },
      PELO_CORTO, 0, true, false, TRAJE_NORMAL, 1.20f, 0.85f, 90, 10, false, HAB_NINGUNA,
      "ALCANCE + VELOCIDAD", ESP_ESTOCADA, "ESTOCADA", 45,
      POSE_GAFAS, "ALCANCE Y VELOCIDAD.", "CALCULADO AL MILIMETRO." },
    // 7 Mafe: gafas, piel clara, cejas prominentes, se enfurece a media vida
    { "MAFE",
      { {70,40,30}, {245,215,195}, {30,140,140}, {40,40,55}, {240,240,240}, {70,40,30}, {0,0,0} },
      PELO_LARGO, 0, true, true, TRAJE_NORMAL, 1.00f, 1.00f, 105, 0, false, HAB_FURIA,
      "FURIA AL 50% VIDA", ESP_BUFF_FURIA, "RUGIDO", 50,
      POSE_CADERA, "NO ME HAGAS ENOJAR.", "TE AVISE: NO ME ENOJES!" },
    // 8 El Profe: gafas, cresta y barba, regenera vida (rival CPU)
    { "EL PROFE",
      { {25,25,25}, {232,190,160}, {70,90,140}, {85,75,60}, {50,40,35}, {30,26,24}, {0,0,0} },
      PELO_CRESTA, 2, true, false, TRAJE_NORMAL, 0.95f, 1.05f, 120, 0, false, HAB_REGENERA,
      "REGENERA VIDA (CPU)", ESP_BUFF_CURA, "RECUPERACION", 60,
      POSE_DEDO, "HOY HAY EVALUACION.", "EXAMEN SORPRESA: REPROBADO!" }
};

// Epílogo del modo arcade para cada personaje (3 líneas de máx. ~55 letras)
const char* const FINALES_ARCADE[NUM_PERSONAJES][3] = {
    { "Juan Felipe vencio al Profe y su juego compilo",
      "a la primera, sin una sola advertencia.",
      "Nadie lo cree, pero es real. FIN." },
    { "Sara es la reina del torneo: sus rizos quedaron",
      "intactos y su orgullo todavia mas alto.",
      "El Profe pidio revancha. Ella dijo que no." },
    { "Tomas derribo al Profe con una sola onda sismica.",
      "El suelo del dojo todavia tiembla.",
      "Dicen que en toda la ciudad se sintio." },
    { "Nelton levanto el trofeo y grito: Ole!",
      "El Profe asegura que fue una embestida legal.",
      "La fiesta duro hasta el amanecer." },
    { "Isa-chan convirtio el estadio en un concierto:",
      "las tarjetas de kpop volaron por todos lados.",
      "El Profe ya tiene su photocard favorita." },
    { "Andres hizo una reverencia al Profe y se fue",
      "en silencio. El verdadero karateca no presume.",
      "Su cinturon negro brillo mas que nunca." },
    { "Julian calculo cada golpe al milimetro.",
      "El Profe reviso los numeros: 100% de precision.",
      "Sus gafas no se movieron ni un centimetro." },
    { "Mafe se enojo... y con eso fue suficiente.",
      "El Profe prometio no hacerla esperar nunca mas.",
      "Sus gafas se empanaron de pura furia." },
    { "El Profe se vencio a si mismo y puso 5.0 a todos.",
      "Nadie entendio como, pero nadie se quejo.",
      "Fin de semestre." }
};

const int NUM_FONDOS = 7;
const char* NOMBRES_FONDOS[NUM_FONDOS] = {
    "CIUDAD AL ATARDECER", "NOCHE ESTRELLADA", "DOJO JAPONES", "PLAYA TROPICAL",
    "ARENA DE LUCHA", "BOSQUE DE BAMBU", "LABORATORIO"
};

struct Personaje {
    float x, y;
    float vx, vy;
    int   salud, salud_max;
    Estado estado;
    int   dir;
    int   cooldown;
    int   frame_timer;
    bool  golpe_aplicado;
    bool  en_suelo;
    bool  guardia;                      // true mientras mantiene la flecha hacia atrás
    bool  bloq_bajo;                    // el bloqueo actual fue en cuclillas
    // apariencia y estadísticas
    Paleta pal;
    EstiloPelo pelo;
    int   barba;
    bool  gafas, cejas;
    Traje traje;
    float vel_mult, fuerza_mult;
    DatosAtaque atq_puno, atq_patada;   // copias propias (alcance/diagonal por personaje)
    bool  patada_diag;
    // habilidades
    Habilidad hab;
    bool  furia;
    int   sin_dano, regen_timer, regen_flash, aviso_timer;
    // energía y especial
    EspTipo esp;
    string esp_nombre;
    int   esp_costo, energia;
    bool  esp_hecho, esp_listo;         // esp_listo: para avisar una sola vez que ya alcanza la energía
    int   curacion;                     // puntos de vida por recuperar (especial del Profe)
    int   esp_aviso;                    // frames que se muestra el nombre del especial
    // movimientos nuevos y personalidad
    bool  agachado_atq;                 // el golpe/patada actual es la versión agachada
    int   aire_atq, aire_timer;         // ataque aéreo: 0 ninguno, 1 golpe, 2 patada; frames desde que empezó
    DatosAtaque atq_puno_ag, atq_barrido;
    bool  derribado;                    // lo lanzaron por el aire (uppercut, barrido, agarre): al caer se levanta
    int   dano_combo_rec, golpes_combo_rec;   // daño y golpes recibidos en el combo actual (para el límite)
    PoseVictoria pose;
    const char* frase_entrada;
    const char* frase_victoria;
    // combos
    int   combo_paso;                   // 0,1,2 = paso actual de la cadena
    int   combo_seq[3];                 // 0 = golpe, 1 = patada
    int   combo_hits, combo_timer;      // contador mostrado en el HUD
    string combo_nombre;
    int   combo_nombre_timer;
    string nombre;                      // etiqueta del HUD ("P1: SARA")
    string alias;                       // solo el nombre ("SARA")
};

struct Tarjeta {                        // proyectil de Isa-chan
    bool activa;
    float x, y, vx;
    int dueno;                          // 0 = jugador 1, 1 = jugador 2
    int dano, color_idx, edad;
    int tipo;                           // 0 = tarjeta (alta), 1 = onda sísmica (baja)
};
const Color COLORES_TARJETA[4] = { {255,150,200}, {150,200,255}, {190,160,255}, {255,230,130} };

struct Controles { int izq, der, abajo, arriba, golpe, patada, especial, agarre; };
// JUGADOR 1 (lado derecho del teclado): flechas + J K L U
// JUGADOR 2 (lado izquierdo): A D S W + F G H T.  Se pueden cambiar aquí (letras en mayúscula).
const Controles CTRL_J1_DEF = { TK_IZQ, TK_DER, TK_ABA, TK_ARR, 'J', 'K', 'L', 'U' };   // valores por defecto
const Controles CTRL_J2_DEF = { 'A', 'D', 'S', 'W', 'F', 'G', 'H', 'T' };
Controles CTRL_J1 = CTRL_J1_DEF;      // controles actuales (se editan en el menú CONTROLES y se guardan)
Controles CTRL_J2 = CTRL_J2_DEF;

struct Entrada {
    bool izq, der, abajo;
    int  salto, puno, patada, especial, agarre;   // buffers de acciones
    bool atras_prev;                 // para detectar el doble toque hacia atrás
    int  atras_timer;
    bool retroceso;                  // pedido de paso rápido hacia atrás
};

// ============================================================================
// 2b. MANDO (GAMEPAD)
// ============================================================================
// Se usan dos APIs de Windows cargadas en tiempo de ejecución (no hace falta enlazar nada extra):
//   - XInput (xinput1_4.dll): mandos tipo Xbox y compatibles.
//   - Joystick de winmm.dll: mandos genéricos (botones 1,2,3,4 = golpe, patada, especial, agarre).
// Si no hay mando conectado simplemente no pasa nada. El mando "escribe" en el mismo arreglo de
// teclas que el teclado, así que respeta las teclas que tengas configuradas en CONTROLES.
struct XIGamepad { unsigned short botones; unsigned char gat_izq, gat_der; short lx, ly, rx, ry; };
struct XIEstado { DWORD paquete; XIGamepad pad; };
typedef DWORD (WINAPI *XInputGetStateFn)(DWORD, XIEstado*);
struct JoyInfoEx { DWORD tam, banderas, x, y, z, r, u, v, botones, num_botones, pov, res1, res2; };
typedef DWORD (WINAPI *JoyGetPosExFn)(DWORD, JoyInfoEx*);

XInputGetStateFn g_xinput = 0;
JoyGetPosExFn g_joy = 0;
bool g_mando_activo = true;          // se puede desactivar en el menú CONTROLES
bool g_bloquear_mando = false;       // true mientras se captura una tecla nueva

struct EstadoMando { bool izq, der, arr, aba, a, b, x, y, start, back; };
EstadoMando g_mando[2];              // estado del mando 1 y del mando 2
bool g_mando_conectado[2];
int g_mando_reintento[2];            // sondear un mando ausente es lento: solo se reintenta cada ~1.8 s

// XInput: botones A B X Y, cruceta, palanca izquierda (con zona muerta), LB/RB como especial
void mando_de_xinput(const XIEstado& s, EstadoMando& m) {
    const int ZONA_MUERTA = 12000;
    unsigned short b = s.pad.botones;
    m.izq = (b & 0x0004) || s.pad.lx < -ZONA_MUERTA;
    m.der = (b & 0x0008) || s.pad.lx >  ZONA_MUERTA;
    m.arr = (b & 0x0001) || s.pad.ly >  ZONA_MUERTA;
    m.aba = (b & 0x0002) || s.pad.ly < -ZONA_MUERTA;
    m.a = (b & 0x1000) != 0;
    m.b = (b & 0x2000) != 0;
    m.x = (b & 0x4000) != 0;
    m.y = (b & 0x8000) != 0 || (b & 0x0100) != 0 || (b & 0x0200) != 0;
    m.start = (b & 0x0010) != 0;
    m.back = (b & 0x0020) != 0;
}

// Joystick genérico: ejes X/Y (centro = 32767), sombrerito (POV) y botones 1-4
void mando_de_joystick(const JoyInfoEx& j, EstadoMando& m) {
    const int CENTRO = 32767, ZONA_MUERTA = 12000;
    m.izq = (int)j.x < CENTRO - ZONA_MUERTA;
    m.der = (int)j.x > CENTRO + ZONA_MUERTA;
    m.arr = (int)j.y < CENTRO - ZONA_MUERTA;
    m.aba = (int)j.y > CENTRO + ZONA_MUERTA;
    if (j.pov != 0xFFFF && j.pov <= 35900) {                      // el sombrerito marca ángulos en centésimas de grado
        if (j.pov >= 31500 || j.pov <= 4500)  m.arr = true;
        if (j.pov >= 4500  && j.pov <= 13500) m.der = true;
        if (j.pov >= 13500 && j.pov <= 22500) m.aba = true;
        if (j.pov >= 22500 && j.pov <= 31500) m.izq = true;
    }
    m.x = (j.botones & 0x01) != 0;       // botón 1 = golpe
    m.a = (j.botones & 0x02) != 0;       // botón 2 = patada
    m.y = (j.botones & 0x04) != 0;       // botón 3 = especial
    m.b = (j.botones & 0x08) != 0;       // botón 4 = agarre
    m.start = (j.botones & 0x0200) != 0 || (j.botones & 0x80) != 0;   // botones 10 u 8
    m.back = (j.botones & 0x0100) != 0;
}

void iniciar_mando() {
    const char* libs[2] = { "xinput1_4.dll", "xinput9_1_0.dll" };
    for (int i = 0; i < 2 && !g_xinput; i++) {
        HMODULE h = LoadLibraryA(libs[i]);
        if (h) g_xinput = (XInputGetStateFn)(void*)GetProcAddress(h, "XInputGetState");
    }
    HMODULE w = LoadLibraryA("winmm.dll");
    if (w) g_joy = (JoyGetPosExFn)(void*)GetProcAddress(w, "joyGetPosEx");
}

// Lee los mandos 1 y 2 (primero XInput; si no hay, el joystick genérico)
void leer_mandos() {
    for (int i = 0; i < 2; i++) {
        if (!g_mando_conectado[i] && g_mando_reintento[i] > 0) { g_mando_reintento[i]--; continue; }
        EstadoMando m = { false, false, false, false, false, false, false, false, false, false };
        bool ok = false;
        if (g_xinput) {
            XIEstado s;
            memset(&s, 0, sizeof s);
            if (g_xinput((DWORD)i, &s) == 0) { mando_de_xinput(s, m); ok = true; }
        }
        if (!ok && g_joy) {
            JoyInfoEx j;
            memset(&j, 0, sizeof j);
            j.tam = sizeof(JoyInfoEx);
            j.banderas = 0xFF;                                       // JOY_RETURNALL
            if (g_joy((DWORD)i, &j) == 0) { mando_de_joystick(j, m); ok = true; }
        }
        g_mando_conectado[i] = ok;
        g_mando[i] = m;
        if (!ok) g_mando_reintento[i] = 90;
    }
}

void pulsar_tecla(int vk, bool activa) { if (activa) g_actual[vk] = true; }

// Traduce el mando a teclas. En los menús: cruceta = flechas, A = ENTER, B = ESC.
// En combate: usa las teclas del jugador (X golpe, A patada, Y especial, B agarre, START = pausa).
void aplicar_mando(const EstadoMando& m, const Controles& c, bool menu) {
    if (menu) {
        pulsar_tecla(TK_IZQ, m.izq);  pulsar_tecla(TK_DER, m.der);
        pulsar_tecla(TK_ARR, m.arr);  pulsar_tecla(TK_ABA, m.aba);
        pulsar_tecla(TK_ENTER, m.a || m.start);
        pulsar_tecla(TK_ESC, m.b || m.back);
    } else {
        pulsar_tecla(c.izq, m.izq);   pulsar_tecla(c.der, m.der);
        pulsar_tecla(c.arriba, m.arr); pulsar_tecla(c.abajo, m.aba);
        pulsar_tecla(c.golpe, m.x);   pulsar_tecla(c.patada, m.a);
        pulsar_tecla(c.especial, m.y); pulsar_tecla(c.agarre, m.b);
        pulsar_tecla('P', m.start);
    }
}

struct Config;
void aplicar_mandos_cfg(int modo, bool menu) {
    if (menu) {
        for (int i = 0; i < 2; i++)
            if (g_mando_conectado[i]) aplicar_mando(g_mando[i], CTRL_J1, true);
    } else {
        if (g_mando_conectado[0]) aplicar_mando(g_mando[0], CTRL_J1, false);
        if (modo == 1 && g_mando_conectado[1]) aplicar_mando(g_mando[1], CTRL_J2, false);   // 2 jugadores: mando 2 = jugador 2
    }
}

struct Config {
    int modo;        // 0 = 1 jugador vs CPU, 1 = 2 jugadores, 2 = arcade, 3 = práctica
    int dificultad;  // 0 fácil, 1 normal, 2 difícil
    int pj1, pj2;
    int fondo;
    int arc_pos, arc_total, arc_continues;   // progreso del modo arcade
    int arc_orden[10];                       // rivales del arcade en orden
    int arc_frames;                          // frames de pelea acumulados en el arcade (para medir el tiempo)
    int arc_seg;                             // tiempo del último arcade completado (segundos)
    bool arc_record;                         // ¿ese tiempo fue récord?
};

enum Pantalla { PANT_MENU, PANT_SEL_J1, PANT_SEL_J2, PANT_SEL_FONDO, PANT_VERSUS,
                PANT_COMBATE, PANT_ARCADE_FIN, PANT_AYUDA, PANT_CONTROLES, PANT_SALIR };

// ============================================================================
// 3. UTILIDADES
// ============================================================================
float minf(float a, float b) { return a < b ? a : b; }
float maxf(float a, float b) { return a > b ? a : b; }
float interpola(float a, float b, float t) { return a + (b - a) * t; }
const float RAD = 0.0174533f;

Color aclarar(const Color& c, int n) {
    Color r = { c.r + n, c.g + n, c.b + n };
    if (r.r > 255) r.r = 255;
    if (r.g > 255) r.g = 255;
    if (r.b > 255) r.b = 255;
    return r;
}

unsigned hash_num(unsigned n) {
    n = n * 2654435761u;
    n ^= n >> 13;
    n *= 1274126177u;
    n ^= n >> 16;
    return n;
}

bool intersecta(const Rect& a, const Rect& b) {
    return a.x1 < b.x2 && a.x2 > b.x1 && a.y1 < b.y2 && a.y2 > b.y1;
}

// Datos del ataque de ESTE personaje (cada uno puede tener alcance/patada distintos)
const DatosAtaque& datos_de(const Personaje& p, Estado e) {
    if (e == KICKING)  return p.agachado_atq ? p.atq_barrido : p.atq_patada;
    if (e == PUNCHING) return p.agachado_atq ? p.atq_puno_ag : p.atq_puno;
    if (e == SHOOTING) return ATQ_TARJETA;
    if (e == ESPECIAL) return DATOS_ESP[p.esp];
    if (e == AGARRE)   return ATQ_AGARRE;
    if (e == JUMPING)  return (p.aire_atq == 2) ? ATQ_AIRE_PAT : ATQ_AIRE_PUNO;   // solo vale si aire_atq > 0
    return p.atq_puno;
}

float dist_puno(const Personaje& p)   { return (float)(ANCHO_CUERPO + p.atq_puno.alcance); }
float dist_patada(const Personaje& p) { return (float)(ANCHO_CUERPO + p.atq_patada.alcance); }
float fuerza_total(const Personaje& p) { return p.fuerza_mult * (p.furia ? FURIA_FUERZA : 1.0f); }
float vel_total(const Personaje& p)    { return p.vel_mult * (p.furia ? FURIA_VEL : 1.0f); }

void cambiar_estado(Personaje& p, Estado nuevo) {
    if (p.estado != nuevo) { p.estado = nuevo; p.frame_timer = 0; }
}

bool esta_atacando(const Personaje& p) {
    return p.estado == PUNCHING || p.estado == KICKING || p.estado == SHOOTING || p.estado == ESPECIAL
        || p.estado == AGARRE;
}

bool puede_actuar(const Personaje& p) {
    return p.en_suelo && (p.estado == IDLE || p.estado == WALKING || p.estado == DUCKING);
}

// Agachado = en DUCKING, o bloqueando en cuclillas
bool agachado(const Personaje& p) {
    return p.estado == DUCKING || (p.estado == BLOCKING && p.bloq_bajo)
        || ((p.estado == PUNCHING || p.estado == KICKING) && p.agachado_atq);   // los ataques agachados bajan el cuerpo
}

// Invulnerable: levantándose tras una caída, o en los primeros frames del paso rápido hacia atrás
bool es_invulnerable(const Personaje& p) {
    return p.estado == LEVANTARSE || (p.estado == RETROCESO && p.frame_timer <= FRAMES_INVUL_RETROCESO);
}

// COMBO: se puede cancelar el ataque en el siguiente SOLO si el actual ya conectó
// y terminó sus frames activos (así hay que acertar para encadenar).
bool puede_encadenar(const Personaje& p) {
    if (p.estado != PUNCHING && p.estado != KICKING) return false;
    if (!p.golpe_aplicado || p.combo_paso >= 2) return false;
    return p.frame_timer > datos_de(p, p.estado).frame_fin;
}

void limitar_pantalla(Personaje& p) {
    float mitad = ANCHO_CUERPO / 2.0f;
    if (p.x < mitad) p.x = mitad;
    if (p.x > ANCHO_VENTANA - mitad) p.x = ANCHO_VENTANA - mitad;
}

Personaje crear_personaje(float x, int dir, int id, bool espejo, const string& etiqueta) {
    const DatosPersonaje& d = PERSONAJES[id];
    Personaje p;
    p.x = x; p.y = SUELO_Y; p.vx = 0; p.vy = 0;
    p.salud = p.salud_max = d.vida;
    p.estado = IDLE; p.dir = dir;
    p.cooldown = 0; p.frame_timer = 0;
    p.golpe_aplicado = false; p.en_suelo = true;
    p.guardia = false; p.bloq_bajo = false;
    p.pal = d.pal;
    if (espejo) { Color t = p.pal.camisa; p.pal.camisa = p.pal.pantalon; p.pal.pantalon = t; }
    p.pelo = d.pelo; p.barba = d.barba; p.gafas = d.gafas; p.cejas = d.cejas; p.traje = d.traje;
    p.vel_mult = d.vel; p.fuerza_mult = d.fuerza;
    p.atq_puno = ATQ_PUNO;
    p.atq_patada = d.patada_diagonal ? ATQ_DIAGONAL : ATQ_PATADA;
    p.atq_puno.alcance += d.bono_alcance;
    p.atq_patada.alcance += d.bono_alcance;
    p.atq_puno_ag = ATQ_PUNO_AG;   p.atq_puno_ag.alcance += d.bono_alcance;
    p.atq_barrido = ATQ_BARRIDO;   p.atq_barrido.alcance += d.bono_alcance;
    p.patada_diag = d.patada_diagonal;
    p.hab = d.hab; p.furia = false;
    p.sin_dano = 0; p.regen_timer = 0; p.regen_flash = 0; p.aviso_timer = 0;
    p.esp = d.esp; p.esp_nombre = d.esp_nombre; p.esp_costo = d.esp_costo;
    p.energia = ENERGIA_INICIAL; p.esp_hecho = false; p.esp_listo = false;
    p.curacion = 0; p.esp_aviso = 0;
    p.agachado_atq = false; p.aire_atq = 0; p.aire_timer = 0;
    p.derribado = false; p.dano_combo_rec = 0; p.golpes_combo_rec = 0;
    p.pose = d.pose; p.frase_entrada = d.frase_entrada; p.frase_victoria = d.frase_victoria;
    p.combo_paso = 0;
    for (int i = 0; i < 3; i++) p.combo_seq[i] = 0;
    p.combo_hits = 0; p.combo_timer = 0; p.combo_nombre = ""; p.combo_nombre_timer = 0;
    p.alias = d.nombre;
    p.nombre = etiqueta + string(d.nombre);
    return p;
}

// ============================================================================
// 3b. SONIDO, EFECTOS DE IMPACTO Y FUENTE GRANDE
// ============================================================================
// ---- SONIDO: se sintetizan ondas simples en memoria (formato WAV de 8 bits) y se
// reproducen con PlaySound. winmm.dll se carga en tiempo de ejecución, así que NO
// hace falta agregar -lwinmm al enlazado. Si algo falla, el juego queda en silencio.
enum Sonido { SND_GOLPE, SND_PATADA, SND_BLOQUEO, SND_REMATE, SND_SALTO, SND_TARJETA, SND_KO,
              SND_ROUND, SND_FIGHT, SND_VICTORIA, SND_DERROTA, SND_MENU, SND_OK, SND_FURIA,
              SND_CURA, SND_ESPECIAL, SND_ONDA, SND_LISTO, SND_AGARRE, NUM_SONIDOS };

const int WAV_MAX = 16000;
const int SAMPLE_RATE = 22050;
unsigned char g_wav[NUM_SONIDOS][WAV_MAX];
unsigned char g_tmp[WAV_MAX];
int g_tmp_n = 0;
bool g_sonido = true;

typedef BOOL (WINAPI *PlaySoundFn)(const char*, HMODULE, DWORD);
PlaySoundFn g_playsound = 0;

void poner16(unsigned char* p, unsigned v) { p[0] = (unsigned char)(v & 255); p[1] = (unsigned char)((v >> 8) & 255); }
void poner32(unsigned char* p, unsigned v) { poner16(p, v & 0xFFFF); poner16(p + 2, v >> 16); }

// Agrega una nota: frecuencia inicial/final (Hz), duración (s), mezcla de ruido (0..1), volumen (0..1)
void snd_agregar(float f0, float f1, float dur, float ruido, float vol) {
    int n = (int)(dur * SAMPLE_RATE);
    float fase = 0;
    for (int i = 0; i < n && g_tmp_n < WAV_MAX - 44; i++) {
        float t = (float)i / n;
        float f = f0 + (f1 - f0) * t;
        fase += f / SAMPLE_RATE;
        float onda = (f < 1.0f) ? 0.0f : ((fase - floor(fase)) < 0.5f ? 1.0f : -1.0f);   // onda cuadrada
        float r = ((rand() % 2001) - 1000) / 1000.0f;
        float env = (1.0f - t) * (1.0f - t);                                            // decae rápido
        float m = (1.0f - ruido) * onda + ruido * r;
        int v = 128 + (int)(120.0f * vol * env * m);
        if (v < 0) v = 0;
        if (v > 255) v = 255;
        g_tmp[g_tmp_n++] = (unsigned char)v;
    }
}

// Cierra el sonido: escribe la cabecera WAV y copia las muestras
void snd_cerrar(int id) {
    int n = g_tmp_n;
    unsigned char* w = g_wav[id];
    memcpy(w, "RIFF", 4);  poner32(w + 4, 36 + n);
    memcpy(w + 8, "WAVEfmt ", 8);
    poner32(w + 16, 16); poner16(w + 20, 1); poner16(w + 22, 1);
    poner32(w + 24, SAMPLE_RATE); poner32(w + 28, SAMPLE_RATE);
    poner16(w + 32, 1); poner16(w + 34, 8);
    memcpy(w + 36, "data", 4); poner32(w + 40, n);
    memcpy(w + 44, g_tmp, n);
    g_tmp_n = 0;
}

void crear_sonidos() {
    HMODULE h = LoadLibraryA("winmm.dll");
    if (h) g_playsound = (PlaySoundFn)(void*)GetProcAddress(h, "PlaySoundA");

    snd_agregar(180, 70, 0.09f, 0.7f, 0.9f);                                   snd_cerrar(SND_GOLPE);
    snd_agregar(140, 50, 0.12f, 0.8f, 1.0f);                                   snd_cerrar(SND_PATADA);
    snd_agregar(900, 500, 0.05f, 0.2f, 0.6f); snd_agregar(400, 300, 0.04f, 0.4f, 0.5f);  snd_cerrar(SND_BLOQUEO);
    snd_agregar(120, 40, 0.25f, 0.7f, 1.0f); snd_agregar(300, 60, 0.15f, 0.5f, 0.8f);    snd_cerrar(SND_REMATE);
    snd_agregar(300, 700, 0.12f, 0.0f, 0.5f);                                  snd_cerrar(SND_SALTO);
    snd_agregar(1200, 1800, 0.05f, 0, 0.5f); snd_agregar(1800, 2400, 0.05f, 0, 0.5f);
    snd_agregar(2400, 3000, 0.06f, 0, 0.4f);                                   snd_cerrar(SND_TARJETA);
    snd_agregar(400, 60, 0.55f, 0.3f, 1.0f);                                   snd_cerrar(SND_KO);
    snd_agregar(440, 440, 0.12f, 0, 0.6f); snd_agregar(0, 0, 0.04f, 0, 0);
    snd_agregar(660, 660, 0.2f, 0, 0.6f);                                      snd_cerrar(SND_ROUND);
    snd_agregar(330, 330, 0.1f, 0, 0.7f); snd_agregar(440, 440, 0.1f, 0, 0.7f);
    snd_agregar(660, 880, 0.25f, 0.1f, 0.8f);                                  snd_cerrar(SND_FIGHT);
    snd_agregar(523, 523, 0.12f, 0, 0.7f); snd_agregar(659, 659, 0.12f, 0, 0.7f);
    snd_agregar(784, 784, 0.12f, 0, 0.7f); snd_agregar(1047, 1047, 0.3f, 0, 0.7f);       snd_cerrar(SND_VICTORIA);
    snd_agregar(300, 100, 0.4f, 0, 0.7f); snd_agregar(200, 60, 0.5f, 0.2f, 0.7f);        snd_cerrar(SND_DERROTA);
    snd_agregar(800, 800, 0.03f, 0, 0.4f);                                     snd_cerrar(SND_MENU);
    snd_agregar(600, 1200, 0.07f, 0, 0.5f);                                    snd_cerrar(SND_OK);
    snd_agregar(80, 200, 0.5f, 0.4f, 0.9f);                                    snd_cerrar(SND_FURIA);
    snd_agregar(600, 900, 0.05f, 0, 0.3f);                                     snd_cerrar(SND_CURA);
    snd_agregar(200, 900, 0.12f, 0.5f, 0.7f); snd_agregar(900, 300, 0.1f, 0.4f, 0.5f);   snd_cerrar(SND_ESPECIAL);
    snd_agregar(90, 50, 0.3f, 0.6f, 1.0f);                                     snd_cerrar(SND_ONDA);
    snd_agregar(880, 880, 0.05f, 0, 0.4f); snd_agregar(1320, 1320, 0.08f, 0, 0.4f);      snd_cerrar(SND_LISTO);
    snd_agregar(150, 60, 0.1f, 0.6f, 0.8f); snd_agregar(80, 40, 0.08f, 0.3f, 0.6f);   snd_cerrar(SND_AGARRE);
}

void reproducir(int id) {
    if (!g_sonido || !g_playsound) return;
    // SND_MEMORY (0x4) | SND_ASYNC (0x1) | SND_NODEFAULT (0x2)
    g_playsound((const char*)g_wav[id], NULL, 0x0004 | 0x0001 | 0x0002);
}

// ---- EFECTOS DE IMPACTO: chispas, congelamiento (hitstop) y temblor de pantalla ----
enum TipoImpacto { IMP_GOLPE, IMP_PATADA, IMP_BLOQUEO, IMP_REMATE, IMP_KO };
struct Chispa { bool activa; float x, y; int edad, tipo; };
const int MAX_CHISPAS = 12;
Chispa g_chispas[MAX_CHISPAS];
int g_hitstop = 0;     // frames que se congela la acción tras un impacto
int g_temblor = 0;     // frames de temblor de pantalla

void limpiar_efectos() {
    for (int i = 0; i < MAX_CHISPAS; i++) g_chispas[i].activa = false;
    g_hitstop = 0;
    g_temblor = 0;
}

void crear_impacto(float x, float y, int tipo) {
    for (int i = 0; i < MAX_CHISPAS; i++) {
        if (g_chispas[i].activa) continue;
        g_chispas[i].activa = true;
        g_chispas[i].x = x; g_chispas[i].y = y;
        g_chispas[i].edad = 0; g_chispas[i].tipo = tipo;
        break;
    }
    int stop = 3, tem = 0, snd = SND_GOLPE;
    if (tipo == IMP_PATADA)       { stop = 3;  snd = SND_PATADA; }
    else if (tipo == IMP_BLOQUEO) { stop = 2;  snd = SND_BLOQUEO; }
    else if (tipo == IMP_REMATE)  { stop = 6;  tem = 8;  snd = SND_REMATE; }
    else if (tipo == IMP_KO)      { stop = 10; tem = 16; snd = SND_KO; }
    if (stop > g_hitstop) g_hitstop = stop;
    if (tem > g_temblor) g_temblor = tem;
    reproducir(snd);
}

void actualizar_chispas() {
    for (int i = 0; i < MAX_CHISPAS; i++) {
        if (!g_chispas[i].activa) continue;
        g_chispas[i].edad++;
        if (g_chispas[i].edad > (g_chispas[i].tipo >= IMP_REMATE ? 16 : 10)) g_chispas[i].activa = false;
    }
}

void dibujar_chispas() {
    for (int i = 0; i < MAX_CHISPAS; i++) {
        const Chispa& c = g_chispas[i];
        if (!c.activa) continue;
        Color col = Color{255, 240, 120};
        if (c.tipo == IMP_BLOQUEO) col = Color{150, 210, 255};
        else if (c.tipo == IMP_REMATE) col = Color{255, 150, 40};
        else if (c.tipo == IMP_KO) col = Color{255, 70, 70};
        int rayos = (c.tipo >= IMP_REMATE) ? 10 : 7;
        float r0 = 4.0f + c.edad * 2.5f;
        float r1 = r0 + 8.0f + ((c.tipo >= IMP_REMATE) ? 8.0f : 0.0f);
        gfx_color(col);
        for (int k = 0; k < rayos; k++) {
            float a = (k * 360.0f / rayos + c.tipo * 11) * RAD;
            int x1 = (int)(c.x + cos(a) * r0), y1 = (int)(c.y + sin(a) * r0);
            int x2 = (int)(c.x + cos(a) * r1), y2 = (int)(c.y + sin(a) * r1);
            gfx_linea(x1, y1, x2, y2);
            gfx_linea(x1 + 1, y1, x2 + 1, y2);
        }
        if (c.edad < 3) {                              // destello blanco inicial
            gfx_color(Color{255, 255, 255});
            gfx_circ_lleno((int)c.x, (int)c.y, 9 - c.edad * 3);
        }
    }
}

// ---- FUENTE GRANDE 5x7 (para carteles, cronómetro y título) ----
// Cada letra se arma con cuadritos de 'esc' píxeles. Solo mayúsculas, números y !.:-/
const char* ORDEN_GLIFOS = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!.:-/ ";
const char* const GLIFOS[42][7] = {
    {"01110","10001","10001","11111","10001","10001","10001"},   // A
    {"11110","10001","10001","11110","10001","10001","11110"},   // B
    {"01110","10001","10000","10000","10000","10001","01110"},   // C
    {"11110","10001","10001","10001","10001","10001","11110"},   // D
    {"11111","10000","10000","11110","10000","10000","11111"},   // E
    {"11111","10000","10000","11110","10000","10000","10000"},   // F
    {"01110","10001","10000","10111","10001","10001","01111"},   // G
    {"10001","10001","10001","11111","10001","10001","10001"},   // H
    {"01110","00100","00100","00100","00100","00100","01110"},   // I
    {"00111","00010","00010","00010","00010","10010","01100"},   // J
    {"10001","10010","10100","11000","10100","10010","10001"},   // K
    {"10000","10000","10000","10000","10000","10000","11111"},   // L
    {"10001","11011","10101","10101","10001","10001","10001"},   // M
    {"10001","11001","10101","10011","10001","10001","10001"},   // N
    {"01110","10001","10001","10001","10001","10001","01110"},   // O
    {"11110","10001","10001","11110","10000","10000","10000"},   // P
    {"01110","10001","10001","10001","10101","10010","01101"},   // Q
    {"11110","10001","10001","11110","10100","10010","10001"},   // R
    {"01111","10000","10000","01110","00001","00001","11110"},   // S
    {"11111","00100","00100","00100","00100","00100","00100"},   // T
    {"10001","10001","10001","10001","10001","10001","01110"},   // U
    {"10001","10001","10001","10001","10001","01010","00100"},   // V
    {"10001","10001","10001","10101","10101","10101","01010"},   // W
    {"10001","10001","01010","00100","01010","10001","10001"},   // X
    {"10001","10001","01010","00100","00100","00100","00100"},   // Y
    {"11111","00001","00010","00100","01000","10000","11111"},   // Z
    {"01110","10001","10011","10101","11001","10001","01110"},   // 0
    {"00100","01100","00100","00100","00100","00100","01110"},   // 1
    {"01110","10001","00001","00010","00100","01000","11111"},   // 2
    {"11110","00001","00001","01110","00001","00001","11110"},   // 3
    {"00010","00110","01010","10010","11111","00010","00010"},   // 4
    {"11111","10000","11110","00001","00001","10001","01110"},   // 5
    {"00110","01000","10000","11110","10001","10001","01110"},   // 6
    {"11111","00001","00010","00100","01000","01000","01000"},   // 7
    {"01110","10001","10001","01110","10001","10001","01110"},   // 8
    {"01110","10001","10001","01111","00001","00010","01100"},   // 9
    {"00100","00100","00100","00100","00100","00000","00100"},   // !
    {"00000","00000","00000","00000","00000","01100","01100"},   // .
    {"00000","01100","01100","00000","01100","01100","00000"},   // :
    {"00000","00000","00000","11111","00000","00000","00000"},   // -
    {"00001","00010","00010","00100","01000","01000","10000"},   // /
    {"00000","00000","00000","00000","00000","00000","00000"}    // espacio
};

int ancho_grande(const string& s, int esc) {
    return s.empty() ? 0 : (int)s.size() * 6 * esc - esc;
}

void texto_grande(int x, int y, const string& s, int esc, const Color& c, bool sombra = true) {
    for (int pasada = (sombra ? 0 : 1); pasada < 2; pasada++) {
        int off = (pasada == 0) ? (esc / 2 + 1) : 0;
        gfx_color(pasada == 0 ? Color{0, 0, 0} : c);
        for (size_t i = 0; i < s.size(); i++) {
            char ch = s[i];
            if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
            if (ch == 0) continue;
            const char* pos = strchr(ORDEN_GLIFOS, ch);
            if (!pos) continue;
            int g = (int)(pos - ORDEN_GLIFOS);
            int gx = x + (int)i * 6 * esc + off, gy = y + off;
            for (int r = 0; r < 7; r++)
                for (int k = 0; k < 5; k++)
                    if (GLIFOS[g][r][k] == '1')
                        gfx_rect_lleno(gx + k * esc, gy + r * esc, gx + (k + 1) * esc - 1, gy + (r + 1) * esc - 1);
        }
    }
}

void texto_grande_centrado(int y, const string& s, int esc, const Color& c) {
    texto_grande((ANCHO_VENTANA - ancho_grande(s, esc)) / 2, y, s, esc, c);
}

// ============================================================================
// 3c. GUARDADO DE DATOS (archivo de texto "street_fighter.dat" junto al juego)
// ============================================================================
// Se guarda: sonido, dificultad, mando, teclas de los dos jugadores y el mejor tiempo del arcade
// de cada personaje. Si el archivo no existe o está dañado, se usan los valores por defecto.
string g_ruta_datos = "street_fighter.dat";
int g_mejor_arcade[NUM_PERSONAJES];      // mejor tiempo del arcade por personaje (segundos, 0 = sin récord)
int g_arcade_completados = 0;

int& campo_ctrl(Controles& c, int i) {
    switch (i) {
        case 0:  return c.izq;
        case 1:  return c.der;
        case 2:  return c.abajo;
        case 3:  return c.arriba;
        case 4:  return c.golpe;
        case 5:  return c.patada;
        case 6:  return c.especial;
        default: return c.agarre;
    }
}

// Los controles son válidos si todas las teclas están entre 1 y 254 y ninguna se repite
bool controles_validos() {
    int teclas[16];
    for (int i = 0; i < 8; i++) { teclas[i] = campo_ctrl(CTRL_J1, i); teclas[8 + i] = campo_ctrl(CTRL_J2, i); }
    for (int i = 0; i < 16; i++) {
        if (teclas[i] < 1 || teclas[i] > 254) return false;
        for (int k = i + 1; k < 16; k++)
            if (teclas[i] == teclas[k]) return false;
    }
    return true;
}

void guardar_datos(const Config& cfg) {
    ofstream f(g_ruta_datos.c_str());
    if (!f) return;
    f << "version 1\n";
    f << "sonido " << (g_sonido ? 1 : 0) << "\n";
    f << "dificultad " << cfg.dificultad << "\n";
    f << "mando " << (g_mando_activo ? 1 : 0) << "\n";
    f << "j1";
    for (int i = 0; i < 8; i++) f << " " << campo_ctrl(CTRL_J1, i);
    f << "\nj2";
    for (int i = 0; i < 8; i++) f << " " << campo_ctrl(CTRL_J2, i);
    f << "\ncompletados " << g_arcade_completados << "\n";
    f << "mejor";
    for (int i = 0; i < NUM_PERSONAJES; i++) f << " " << g_mejor_arcade[i];
    f << "\n";
}

void cargar_datos(Config& cfg) {
    ifstream f(g_ruta_datos.c_str());
    if (!f) return;
    string clave;
    while (f >> clave) {
        int v = 0;
        if (clave == "sonido")          { f >> v; g_sonido = (v != 0); }
        else if (clave == "dificultad") { f >> v; if (v >= 0 && v <= 2) cfg.dificultad = v; }
        else if (clave == "mando")      { f >> v; g_mando_activo = (v != 0); }
        else if (clave == "j1")         { for (int i = 0; i < 8; i++) { v = 0; f >> v; campo_ctrl(CTRL_J1, i) = v; } }
        else if (clave == "j2")         { for (int i = 0; i < 8; i++) { v = 0; f >> v; campo_ctrl(CTRL_J2, i) = v; } }
        else if (clave == "completados"){ f >> v; g_arcade_completados = (v > 0) ? v : 0; }
        else if (clave == "mejor")      { for (int i = 0; i < NUM_PERSONAJES; i++) { v = 0; f >> v; g_mejor_arcade[i] = (v > 0) ? v : 0; } }
        else { string resto; getline(f, resto); }                   // clave desconocida: se ignora la línea
    }
    if (!controles_validos()) { CTRL_J1 = CTRL_J1_DEF; CTRL_J2 = CTRL_J2_DEF; }   // archivo dañado o con teclas repetidas
}

// ============================================================================
// 4. HITBOXES Y HURTBOXES
//    HURTBOX: el cuerpo (se encoge al agacharse).
//    HITBOX : solo existe en los frames activos de un golpe/patada y sale hacia
//             donde mira el personaje. El golpe va al pecho (el rival agachado
//             lo esquiva); la patada va a las piernas; la patada diagonal de
//             Andres va alta pero baja lo suficiente para tocar al agachado.
// ============================================================================
Rect obtener_hurtbox(const Personaje& p) {
    float alto = agachado(p) ? ALTO_AGACHADO : ALTO_PIE;
    Rect r;
    r.x1 = p.x - ANCHO_CUERPO / 2.0f;
    r.x2 = p.x + ANCHO_CUERPO / 2.0f;
    r.y1 = p.y - alto;
    r.y2 = p.y;
    return r;
}

// Hitbox de los especiales cuerpo a cuerpo (los proyectiles y los buffs no tienen)
bool hitbox_especial(const Personaje& p, Rect& hb) {
    const DatosAtaque& d = datos_esp(p.esp);
    if (d.dano <= 0 || p.esp == ESP_ONDA || p.esp == ESP_TARJETAS) return false;
    if (p.frame_timer < d.frame_ini || p.frame_timer > d.frame_fin) return false;
    if (p.esp == ESP_VOLADORA && p.en_suelo) return false;       // solo mientras vuela
    float borde = p.x + p.dir * (ANCHO_CUERPO / 2.0f);
    float lejos = borde + p.dir * d.alcance;
    hb.x1 = minf(borde, lejos);
    hb.x2 = maxf(borde, lejos);
    if (p.esp == ESP_TORNADO) {                                   // el torbellino golpea a ambos lados
        hb.x1 = p.x - (ANCHO_CUERPO / 2.0f + d.alcance);
        hb.x2 = p.x + (ANCHO_CUERPO / 2.0f + d.alcance);
    }
    hb.y1 = p.y - d.alt_max;
    hb.y2 = p.y - d.alt_min;
    return true;
}

// Hitbox del ataque aéreo: existe desde frame_ini hasta que aterriza
bool hitbox_aereo(const Personaje& p, Rect& hb) {
    if (p.aire_atq == 0 || p.en_suelo) return false;
    const DatosAtaque& d = (p.aire_atq == 2) ? ATQ_AIRE_PAT : ATQ_AIRE_PUNO;
    if (p.aire_timer < d.frame_ini) return false;
    float borde = p.x + p.dir * (ANCHO_CUERPO / 2.0f);
    float lejos = borde + p.dir * d.alcance;
    hb.x1 = minf(borde, lejos);
    hb.x2 = maxf(borde, lejos);
    hb.y1 = p.y - d.alt_max;          // relativo a los pies: acompaña al personaje mientras salta
    hb.y2 = p.y - d.alt_min;
    return true;
}

// Hitbox del agarre: muy corta, solo en sus frames activos
bool hitbox_agarre(const Personaje& p, Rect& hb) {
    if (p.frame_timer < ATQ_AGARRE.frame_ini || p.frame_timer > ATQ_AGARRE.frame_fin) return false;
    float borde = p.x + p.dir * (ANCHO_CUERPO / 2.0f);
    float lejos = borde + p.dir * ATQ_AGARRE.alcance;
    hb.x1 = minf(borde, lejos);
    hb.x2 = maxf(borde, lejos);
    hb.y1 = p.y - ATQ_AGARRE.alt_max;
    hb.y2 = p.y - ATQ_AGARRE.alt_min;
    return true;
}

bool obtener_hitbox(const Personaje& p, Rect& hb) {
    if (p.estado == ESPECIAL) return hitbox_especial(p, hb);
    if (p.estado == JUMPING) return hitbox_aereo(p, hb);
    if (p.estado == AGARRE) return hitbox_agarre(p, hb);
    if (p.estado != PUNCHING && p.estado != KICKING) return false;
    const DatosAtaque& d = datos_de(p, p.estado);
    if (p.frame_timer < d.frame_ini || p.frame_timer > d.frame_fin) return false;

    float borde = p.x + p.dir * (ANCHO_CUERPO / 2.0f);
    float lejos = borde + p.dir * d.alcance;
    hb.x1 = minf(borde, lejos);
    hb.x2 = maxf(borde, lejos);
    hb.y1 = p.y - d.alt_max;
    hb.y2 = p.y - d.alt_min;
    return true;
}

// BLOQUEO: hay que mantener la flecha hacia atrás (guardia) y estar libre en el piso.
//   - De pie frena los ataques ALTOS (golpe, tarjeta, patada diagonal).
//   - Agachado frena los ataques BAJOS (la patada normal).
// Así la patada baja rompe la guardia de pie y la diagonal rompe la de agachado.
bool bloquea(const Personaje& def, const DatosAtaque& d) {
    if (!def.guardia || !def.en_suelo) return false;
    if (def.estado != IDLE && def.estado != WALKING && def.estado != DUCKING && def.estado != BLOCKING)
        return false;
    return agachado(def) ? d.bajo : !d.bajo;
}

void ganar_energia(Personaje& p, int n) {
    p.energia += n;
    if (p.energia > ENERGIA_MAX) p.energia = ENERGIA_MAX;
}

// Un golpe bloqueado deja solo un 20% de daño y nunca mata (la vida mínima es 1).
// Bloquear también da un poco de energía (a ambos).
void aplicar_bloqueo(Personaje& atq, Personaje& def, int dano, int dir) {
    int roce = (int)(dano * 0.2f);
    def.salud -= roce;
    if (def.salud < 1) def.salud = 1;
    def.bloq_bajo = agachado(def);       // se decide antes de cambiar el estado
    def.estado = BLOCKING;
    def.frame_timer = 0;
    def.vx = dir * 3.5f;
    def.sin_dano = 0;
    ganar_energia(atq, 4);
    ganar_energia(def, 3);
}

// Aplica daño, empuje y aturdimiento; además suma al contador de combo y a la energía.
// Si la vida llega a 0 el defensor pasa al estado KO (cae al piso).
// La EMBESTIDA del Toro tiene ARMADURA: mientras avanza recibe la mitad del daño y no se interrumpe.
// LIMITE DE COMBOS: cada golpe seguido hace un 10% menos de daño (mínimo 50%) y un combo no puede
// quitar más del 45% de la vida máxima. El contador se reinicia cuando el defensor recupera el control.
void recibir_golpe(Personaje& atq, Personaje& def, int dano, float knock, int dir, int stun_extra) {
    float escala = 1.0f - COMBO_ESCALA * def.golpes_combo_rec;
    if (escala < 0.5f) escala = 0.5f;
    dano = (int)(dano * escala + 0.5f);
    if (dano < 1) dano = 1;
    int tope = def.salud_max * COMBO_TOPE_PORC / 100;
    if (def.dano_combo_rec >= tope) dano = 0;                        // tope alcanzado: los golpes siguientes ya no quitan vida
    else if (def.dano_combo_rec + dano > tope) dano = tope - def.dano_combo_rec;
    def.golpes_combo_rec++;
    def.dano_combo_rec += dano;

    bool armadura = (def.estado == ESPECIAL && def.esp == ESP_EMBESTIDA && def.frame_timer >= 2
                     && def.frame_timer <= datos_esp(ESP_EMBESTIDA).frame_fin + 2);
    if (armadura) dano = (dano + 1) / 2;
    def.salud -= dano;
    if (def.salud < 0) def.salud = 0;
    def.sin_dano = 0;
    ganar_energia(def, 8);
    ganar_energia(atq, 10 + (stun_extra > 0 ? 5 : 0));
    if (def.salud <= 0) {
        def.estado = KO;
        def.frame_timer = 0;
        def.vx = dir * 7.0f;
    } else if (!armadura) {
        def.estado = HIT;
        def.frame_timer = -stun_extra;   // el remate aturde más tiempo
        def.vx = dir * knock;
    }
    if (atq.combo_timer > 0) atq.combo_hits++; else atq.combo_hits = 1;
    atq.combo_timer = 45;
}

// AGARRE: ignora la guardia. Solo agarra a quien está en el piso y libre (no en el aire, aturdido o K.O.).
// Si conecta, lanza al rival por encima del hombro; si falla, el atacante queda expuesto.
void resolver_agarre(Personaje& atq, Personaje& def) {
    if (atq.golpe_aplicado) return;
    Rect hb;
    if (!obtener_hitbox(atq, hb)) return;
    if (es_invulnerable(def)) return;
    if (!def.en_suelo || def.estado == KO || def.estado == HIT || def.estado == VICTORIA) return;
    Rect hu = obtener_hurtbox(def);
    if (!intersecta(hb, hu)) return;

    atq.golpe_aplicado = true;
    int dano = (int)(ATQ_AGARRE.dano * fuerza_total(atq) + 0.5f);
    if (dano < 1) dano = 1;
    float ix = (maxf(hb.x1, hu.x1) + minf(hb.x2, hu.x2)) / 2.0f;
    float iy = (maxf(hb.y1, hu.y1) + minf(hb.y2, hu.y2)) / 2.0f;
    recibir_golpe(atq, def, dano, 8.0f, atq.dir, 10);
    if (def.estado != KO) {
        def.vy = -9.0f;                 // sale volando por encima del hombro
        def.en_suelo = false;
        def.vx = atq.dir * 5.0f;
        def.derribado = true;
    }
    crear_impacto(ix, iy, def.estado == KO ? IMP_KO : IMP_REMATE);
}

void resolver_ataque(Personaje& atq, Personaje& def) {
    if (atq.estado == AGARRE) { resolver_agarre(atq, def); return; }
    if (atq.golpe_aplicado) return;
    Rect hb;
    if (!obtener_hitbox(atq, hb)) return;
    Rect hu = obtener_hurtbox(def);
    if (!intersecta(hb, hu)) return;

    if (es_invulnerable(def)) return;     // levantándose o en el paso atrás: no se le puede golpear (el ataque sigue activo)
    const DatosAtaque& d = datos_de(atq, atq.estado);
    bool especial = (atq.estado == ESPECIAL);
    bool aereo = (atq.estado == JUMPING);
    bool barrido = (atq.estado == KICKING && atq.agachado_atq);
    int paso = (especial || aereo) ? 0 : atq.combo_paso;
    int dano = (int)(d.dano * fuerza_total(atq) * MULT_COMBO[paso] + 0.5f);
    if (dano < 1) dano = 1;
    // Punto de contacto (centro de la zona donde se cruzan las dos cajas)
    float ix = (maxf(hb.x1, hu.x1) + minf(hb.x2, hu.x2)) / 2.0f;
    float iy = (maxf(hb.y1, hu.y1) + minf(hb.y2, hu.y2)) / 2.0f;
    atq.golpe_aplicado = true;           // también permite encadenar si te bloquean

    int dir = atq.dir;
    if (especial && atq.esp == ESP_TORNADO) dir = (def.x >= atq.x) ? 1 : -1;   // empuja hacia afuera

    if (bloquea(def, d)) {
        aplicar_bloqueo(atq, def, dano, dir);
        crear_impacto(ix, iy, IMP_BLOQUEO);
        return;
    }
    bool remate = (paso == 2);
    float kb = remate ? KB_REMATE : KB_NORMAL;
    int stun = remate ? 10 : 0;
    if (especial) { kb = (atq.esp == ESP_EMBESTIDA) ? 11.0f : 9.0f; stun = 6; }
    if (barrido) stun = 6;
    recibir_golpe(atq, def, dano, kb, dir, stun);
    if (especial && atq.esp == ESP_UPPERCUT && def.estado != KO) {   // lanza al rival por los aires
        def.vy = -13.0f;
        def.en_suelo = false;
        def.derribado = true;
    }
    if (barrido && def.estado != KO) {                               // el barrido derriba: lo hace tropezar
        def.vy = -7.0f;
        def.en_suelo = false;
        def.derribado = true;
    }
    if (remate) {
        int idx = atq.combo_seq[0] * 4 + atq.combo_seq[1] * 2 + atq.combo_seq[2];
        atq.combo_nombre = NOMBRES_COMBO[idx];
        atq.combo_nombre_timer = 80;
    }
    int tipo = (remate || especial || barrido) ? IMP_REMATE
             : ((atq.estado == KICKING || (aereo && atq.aire_atq == 2)) ? IMP_PATADA : IMP_GOLPE);
    if (def.estado == KO) tipo = IMP_KO;
    crear_impacto(ix, iy, tipo);
}

// ============================================================================
// 5. TARJETAS DE KPOP (proyectiles de Isa-chan)
// ============================================================================
// Lanza un proyectil: las tarjetas de Isa-chan (altas) o la onda sísmica de Tomás (baja, por el piso)
void lanzar_tarjeta(Tarjeta* arr, const Personaje& p, int dueno) {
    int activas = 0;
    for (int i = 0; i < MAX_TARJETAS; i++)
        if (arr[i].activa && arr[i].dueno == dueno) activas++;
    if (activas >= 3) return;
    bool onda = (p.esp == ESP_ONDA);
    for (int i = 0; i < MAX_TARJETAS; i++) {
        if (arr[i].activa) continue;
        arr[i].activa = true;
        arr[i].x = p.x + p.dir * (onda ? 28.0f : 30.0f);
        arr[i].y = p.y - (onda ? 14.0f : 78.0f);       // la onda va pegada al piso
        arr[i].vx = p.dir * (onda ? 6.0f : VEL_TARJETA);
        arr[i].dueno = dueno;
        arr[i].dano = onda ? 11 : 6;
        arr[i].color_idx = rand() % 4;
        arr[i].edad = 0;
        arr[i].tipo = onda ? 1 : 0;
        reproducir(onda ? SND_ONDA : SND_TARJETA);
        return;
    }
}

// Cada proyectil avanza y, si su caja toca la hurtbox del rival, le hace daño.
// Las tarjetas son ataques altos (se esquivan agachado o saltando y se bloquean de pie).
// La onda es un ataque bajo: se esquiva saltando y se bloquea agachado.
void actualizar_tarjetas(Tarjeta* arr, Personaje& j1, Personaje& j2) {
    // 1) Todos los proyectiles avanzan
    for (int i = 0; i < MAX_TARJETAS; i++) {
        Tarjeta& t = arr[i];
        if (!t.activa) continue;
        t.x += t.vx;
        t.edad++;
        if (t.x < -30 || t.x > ANCHO_VENTANA + 30) t.activa = false;
    }

    // 2) CHOQUE entre proyectiles de jugadores distintos: se anulan y dejan una chispa.
    //    (La caja se ensancha con la velocidad para que no se atraviesen en un solo paso.)
    for (int i = 0; i < MAX_TARJETAS; i++) {
        for (int k = i + 1; k < MAX_TARJETAS; k++) {
            Tarjeta& a = arr[i];
            Tarjeta& b = arr[k];
            if (!a.activa || !b.activa || a.dueno == b.dueno) continue;
            float ax = ((a.tipo == 1) ? 10.0f : 8.0f) + fabs(a.vx) / 2, ay = (a.tipo == 1) ? 14.0f : 11.0f;
            float bx = ((b.tipo == 1) ? 10.0f : 8.0f) + fabs(b.vx) / 2, by = (b.tipo == 1) ? 14.0f : 11.0f;
            Rect ra = { a.x - ax, a.y - ay, a.x + ax, a.y + ay };
            Rect rb = { b.x - bx, b.y - by, b.x + bx, b.y + by };
            if (intersecta(ra, rb)) {
                a.activa = false;
                b.activa = false;
                crear_impacto((a.x + b.x) / 2, (a.y + b.y) / 2, IMP_BLOQUEO);
            }
        }
    }

    // 3) Los que siguen vivos golpean al rival
    for (int i = 0; i < MAX_TARJETAS; i++) {
        Tarjeta& t = arr[i];
        if (!t.activa) continue;
        Personaje& atq = (t.dueno == 0) ? j1 : j2;
        Personaje& def = (t.dueno == 0) ? j2 : j1;
        if (es_invulnerable(def)) continue;                    // el proyectil lo atraviesa
        float mx = (t.tipo == 1) ? 10.0f : 8.0f, my = (t.tipo == 1) ? 14.0f : 11.0f;
        Rect caja = { t.x - mx, t.y - my, t.x + mx, t.y + my };
        if (intersecta(caja, obtener_hurtbox(def))) {
            int dano = (int)(t.dano * fuerza_total(atq) + 0.5f);
            if (dano < 1) dano = 1;
            int dir = (t.vx > 0) ? 1 : -1;
            t.activa = false;
            if (bloquea(def, t.tipo == 1 ? ATQ_ONDA : ATQ_TARJETA)) {
                aplicar_bloqueo(atq, def, dano, dir);
                crear_impacto(t.x, t.y, IMP_BLOQUEO);
            } else {
                recibir_golpe(atq, def, dano, 3.0f, dir, 0);
                crear_impacto(t.x, t.y, def.estado == KO ? IMP_KO : IMP_GOLPE);
            }
        }
    }
}

void dibujar_tarjetas(const Tarjeta* arr, bool debug) {
    for (int i = 0; i < MAX_TARJETAS; i++) {
        const Tarjeta& t = arr[i];
        if (!t.activa) continue;
        int x = (int)t.x, y = (int)t.y;
        if (t.tipo == 1) {                                 // onda sísmica: tres púas de roca
            int dir = (t.vx > 0) ? 1 : -1;
            for (int k = -1; k <= 1; k++) {
                int alto = 28 - abs(k) * 8 + (t.edad + k * 2) % 3;
                int bx = x + k * 8;
                gfx_color(Color{140, 95, 50});
                gfx_rect_lleno(bx - 3, y + 14 - alto, bx + 3, y + 14);
                gfx_color(Color{200, 150, 90});
                gfx_rect_lleno(bx - 3, y + 14 - alto, bx - 1, y + 14);
            }
            gfx_color(Color{190, 160, 110});               // polvo detrás
            gfx_circ_lleno(x - dir * 14, y + 10, 4);
            gfx_circ_lleno(x - dir * 24, y + 12, 3);
            if (debug) { gfx_color(Color{255, 0, 0}); gfx_rect(x - 10, y - 14, x + 10, y + 14); }
            continue;
        }
        float w = 3.0f + 5.0f * fabs(cos(t.edad * 0.45f));     // tarjeta girando como moneda
        gfx_color(Color{255, 255, 255});
        gfx_rect_lleno(x - (int)w - 1, y - 12, x + (int)w + 1, y + 12);
        gfx_color(COLORES_TARJETA[t.color_idx]);
        gfx_rect_lleno(x - (int)w, y - 11, x + (int)w, y + 11);
        if (w > 5.0f) {                                        // corazoncito
            gfx_color(Color{255, 60, 120});
            gfx_circ_lleno(x - 2, y - 3, 2);
            gfx_circ_lleno(x + 2, y - 3, 2);
            gfx_rect_lleno(x - 3, y - 2, x + 3, y + 1);
        }
        gfx_color(Color{255, 255, 255});                       // destellos de estela
        int atras = (t.vx > 0) ? -1 : 1;
        gfx_rect_lleno(x + atras * 14, y - 6, x + atras * 14 + 2, y - 4);
        gfx_rect_lleno(x + atras * 22, y + 4, x + atras * 22 + 2, y + 6);
        if (debug) {
            gfx_color(Color{255, 0, 0});
            gfx_rect(x - 8, y - 11, x + 8, y + 11);
        }
    }
}

// ============================================================================
// 6. FÍSICAS Y ESTADOS
// ============================================================================
// 'encadenar' = true cuando es el siguiente paso de un combo
// 'agachado' = versión agachada del golpe (rápido) o de la patada (barrido)
void iniciar_ataque(Personaje& p, Estado tipo, int pausa_extra, bool encadenar = false, bool agachado = false) {
    p.agachado_atq = agachado;
    const DatosAtaque& d = datos_de(p, tipo);
    if (encadenar && p.combo_paso < 2) p.combo_paso++; else p.combo_paso = 0;
    p.combo_seq[p.combo_paso] = (tipo == KICKING) ? 1 : 0;
    p.estado = tipo;
    p.frame_timer = 0;
    p.vx = 0;
    p.golpe_aplicado = false;
    p.cooldown = d.duracion + pausa_extra;
}

// Ataque en el aire: 1 = golpe, 2 = patada. Solo uno por salto.
void iniciar_ataque_aereo(Personaje& p, int tipo) {
    p.aire_atq = tipo;
    p.aire_timer = 0;
    p.golpe_aplicado = false;
}

// PASO RAPIDO HACIA ATRAS (doble toque atrás): se aleja rápido y es invulnerable los primeros frames
void iniciar_retroceso(Personaje& p) {
    p.estado = RETROCESO;
    p.frame_timer = 0;
    p.golpe_aplicado = false;
    p.combo_paso = 0;
    p.agachado_atq = false;
    p.cooldown = FRAMES_RETROCESO + 8;           // no se puede encadenar sin fin
    reproducir(SND_SALTO);
}

// AGARRE: comienza en el piso. Si falla queda expuesto mucho tiempo (duracion 24 + pausa)
void iniciar_agarre(Personaje& p) {
    p.estado = AGARRE;
    p.frame_timer = 0;
    p.vx = 0;
    p.golpe_aplicado = false;
    p.combo_paso = 0;
    p.agachado_atq = false;
    p.cooldown = ATQ_AGARRE.duracion + 12;
    reproducir(SND_AGARRE);
}

// ¿Puede usar su especial? Necesita energía, no estar en cooldown y que el efecto sirva de algo.
bool puede_especial(const Personaje& p, bool ignorar_cooldown = false) {
    if (p.esp == ESP_NINGUNO || p.energia < p.esp_costo) return false;
    if (!ignorar_cooldown && p.cooldown > 0) return false;
    if (p.esp == ESP_BUFF_FURIA && p.furia) return false;
    if (p.esp == ESP_BUFF_CURA && p.salud >= p.salud_max) return false;
    return true;
}

// Los especiales dejan al personaje vulnerable un rato al terminar (la voladora, más)
void terminar_especial(Personaje& p) {
    cambiar_estado(p, RECOVERY);
    p.frame_timer = (p.esp == ESP_VOLADORA) ? -12 : -4;
    p.vx = 0;
}

void iniciar_especial(Personaje& p) {
    p.energia -= p.esp_costo;
    if (p.energia < 0) p.energia = 0;
    p.estado = (p.esp == ESP_TARJETAS || p.esp == ESP_ONDA) ? SHOOTING : ESPECIAL;
    p.frame_timer = 0;
    p.vx = 0;
    p.golpe_aplicado = false;
    p.combo_paso = 0;
    p.esp_hecho = false;
    p.esp_aviso = 50;
    int dur = (p.estado == SHOOTING) ? ATQ_TARJETA.duracion : datos_esp(p.esp).duracion;
    p.cooldown = dur + ((p.esp == ESP_TARJETAS) ? 30 : 15);
    if (p.estado == ESPECIAL) reproducir(SND_ESPECIAL);
}

void iniciar_salto(Personaje& p) {
    p.vy = V_SALTO;
    p.en_suelo = false;
    cambiar_estado(p, JUMPING);
    p.aire_atq = 0;
    p.aire_timer = 0;
    reproducir(SND_SALTO);
}

void actualizar_personaje(Personaje& p) {
    p.frame_timer++;
    if (p.cooldown > 0) p.cooldown--;
    if (p.combo_timer > 0) { p.combo_timer--; if (p.combo_timer == 0) p.combo_hits = 0; }
    if (p.combo_nombre_timer > 0) p.combo_nombre_timer--;
    if (p.aviso_timer > 0) p.aviso_timer--;
    if (p.esp_aviso > 0) p.esp_aviso--;
    if (p.aire_atq > 0) p.aire_timer++;
    if (p.regen_flash > 0) p.regen_flash--;

    if (p.estado == PUNCHING || p.estado == KICKING) {
        const DatosAtaque& d = datos_de(p, p.estado);
        // En los pasos 2 y 3 del combo el atacante avanza durante la preparación del golpe
        p.vx = (p.combo_paso > 0 && p.frame_timer < d.frame_ini) ? p.dir * LUNGE : 0;
        if (p.frame_timer >= d.duracion) cambiar_estado(p, RECOVERY);
    } else if (p.estado == SHOOTING) {
        p.vx = 0;
        if (p.frame_timer >= ATQ_TARJETA.duracion) cambiar_estado(p, RECOVERY);
    } else if (p.estado == AGARRE) {
        p.vx = 0;
        if (p.frame_timer >= ATQ_AGARRE.duracion) cambiar_estado(p, RECOVERY);
    } else if (p.estado == LEVANTARSE) {            // se levanta tras la caída (invulnerable)
        p.vx *= 0.8f;
        if (p.frame_timer >= FRAMES_LEVANTAR) cambiar_estado(p, IDLE);
    } else if (p.estado == RETROCESO) {             // paso rápido hacia atrás
        p.vx = (p.frame_timer <= 10) ? -p.dir * 8.0f : 0.0f;
        if (p.frame_timer >= FRAMES_RETROCESO) { p.vx = 0; cambiar_estado(p, IDLE); }
    } else if (p.estado == VICTORIA) {
        p.vx *= 0.8f;                                // celebra quieto
    } else if (p.estado == ESPECIAL) {
        const DatosAtaque& d = datos_esp(p.esp);
        int t = p.frame_timer;
        p.vx = 0;
        if (p.esp == ESP_EMBESTIDA && t >= 5 && t <= 18)      p.vx = p.dir * 9.0f;    // carga del toro
        else if (p.esp == ESP_ESTOCADA && t >= 3 && t <= 12)  p.vx = p.dir * 11.0f;   // estocada veloz
        else if (p.esp == ESP_VOLADORA) {
            if (t == 1) { p.vy = -12.0f; p.vx = p.dir * 7.0f; p.en_suelo = false; }   // salta hacia adelante
            else if (!p.en_suelo) p.vx = p.dir * 7.0f;
        }
        if (p.esp == ESP_BUFF_FURIA && t == d.frame_ini && !p.furia) {                // RUGIDO: furia al instante
            p.furia = true;
            p.aviso_timer = 100;
            reproducir(SND_FURIA);
        }
        if (p.esp == ESP_BUFF_CURA && t == d.frame_ini) p.curacion = 30;              // RECUPERACION
        if (t >= d.duracion && (p.esp != ESP_VOLADORA || p.en_suelo)) terminar_especial(p);
    } else if (p.estado == RECOVERY) {
        if (p.frame_timer >= FRAMES_RECUP) cambiar_estado(p, IDLE);
    } else if (p.estado == HIT) {
        p.vx *= 0.85f;
        if (fabs(p.vx) < 0.5f) p.vx = 0;
        if (p.frame_timer >= FRAMES_HIT && p.en_suelo) cambiar_estado(p, IDLE);
    } else if (p.estado == BLOCKING) {            // aturdimiento corto al bloquear
        p.vx *= 0.8f;
        if (fabs(p.vx) < 0.5f) p.vx = 0;
        if (p.frame_timer >= FRAMES_BLOCK) cambiar_estado(p, IDLE);
    } else if (p.estado == KO) {                  // cae y se desliza hasta detenerse
        p.vx *= 0.88f;
        if (fabs(p.vx) < 0.3f) p.vx = 0;
    }
    if (!esta_atacando(p) && p.estado != RECOVERY) p.combo_paso = 0;
    if (!esta_atacando(p)) p.agachado_atq = false;

    p.x += p.vx;

    if (!p.en_suelo) {
        p.vy += GRAVEDAD;
        p.y  += p.vy;
        if (p.y >= SUELO_Y) {
            p.y = SUELO_Y;
            p.vy = 0;
            p.en_suelo = true;
            p.aire_atq = 0; p.aire_timer = 0;            // el ataque aéreo termina al aterrizar
            if (p.estado == JUMPING) { p.vx = 0; cambiar_estado(p, IDLE); }
            else if (p.estado == ESPECIAL && p.esp == ESP_VOLADORA) terminar_especial(p);   // aterrizó
            if (p.derribado) {                           // cayó derribado: se levanta con invulnerabilidad
                p.derribado = false;
                if (p.estado != KO) { cambiar_estado(p, LEVANTARSE); p.vx = 0; }
            }
        }
    }
    if (puede_actuar(p)) { p.dano_combo_rec = 0; p.golpes_combo_rec = 0; }   // recuperó el control: termina el combo
    limitar_pantalla(p);
}

// Habilidades pasivas: FURIA (Mafe) y REGENERACION (El Profe)
void actualizar_habilidades(Personaje& p) {
    if (p.salud <= 0) return;
    // Curación pendiente (especial del Profe): 1 punto de vida cada 2 frames
    if (p.curacion > 0) {
        if (p.salud >= p.salud_max) p.curacion = 0;
        else if (p.frame_timer % 2 == 0) { p.salud++; p.curacion--; p.regen_flash = 12; }
    }
    // Aviso sonoro cuando la energía alcanza el costo del especial
    bool listo = (p.esp != ESP_NINGUNO && p.energia >= p.esp_costo);
    if (listo && !p.esp_listo) reproducir(SND_LISTO);
    p.esp_listo = listo;
    if (p.hab == HAB_FURIA && !p.furia && p.salud <= p.salud_max / 2) {
        p.furia = true;                 // +fuerza, +velocidad y cambio de skin
        p.aviso_timer = 100;
        reproducir(SND_FURIA);
    }
    if (p.hab == HAB_REGENERA) {
        if (p.sin_dano < 10000) p.sin_dano++;
        if (p.sin_dano > REGEN_ESPERA && p.salud < p.salud_max) {
            p.regen_timer++;
            if (p.regen_timer >= REGEN_CADA) {
                p.regen_timer = 0;
                p.salud++;
                p.regen_flash = 12;
                if (p.salud % 4 == 0) reproducir(SND_CURA);
            }
        } else {
            p.regen_timer = 0;
        }
    }
}

void separar_cuerpos(Personaje& a, Personaje& b) {
    Rect ha = obtener_hurtbox(a), hb = obtener_hurtbox(b);
    if (!intersecta(ha, hb)) return;

    float solape = minf(ha.x2, hb.x2) - maxf(ha.x1, hb.x1);
    float mitad = solape / 2.0f;
    if (a.x <= b.x) { a.x -= mitad; b.x += mitad; }
    else            { a.x += mitad; b.x -= mitad; }
    limitar_pantalla(a);
    limitar_pantalla(b);

    ha = obtener_hurtbox(a); hb = obtener_hurtbox(b);
    if (intersecta(ha, hb)) {
        float resto = minf(ha.x2, hb.x2) - maxf(ha.x1, hb.x1);
        float centro = ANCHO_VENTANA / 2.0f;
        if (a.x <= b.x) { if (b.x > centro) a.x -= resto; else b.x += resto; }
        else            { if (a.x > centro) b.x -= resto; else a.x += resto; }
        limitar_pantalla(a);
        limitar_pantalla(b);
    }
}

void mirar_al_rival(Personaje& p, const Personaje& rival) {
    if (puede_actuar(p)) p.dir = (rival.x >= p.x) ? 1 : -1;
}

// ============================================================================
// 7. CONTROL HUMANO
// ============================================================================
void actualizar_entrada(Entrada& e, const Controles& c) {
    e.izq = pulsada(c.izq);
    e.der = pulsada(c.der);
    e.abajo = pulsada(c.abajo);
    if (e.salto > 0) e.salto--;
    if (e.puno > 0) e.puno--;
    if (e.patada > 0) e.patada--;
    if (e.especial > 0) e.especial--;
    if (e.agarre > 0) e.agarre--;
    if (nueva(c.arriba))   e.salto    = BUFFER_ACCION;
    if (nueva(c.golpe))    e.puno     = BUFFER_ACCION;
    if (nueva(c.patada))   e.patada   = BUFFER_ACCION;
    if (nueva(c.especial)) e.especial = BUFFER_ACCION;
    if (nueva(c.agarre))   e.agarre   = BUFFER_ACCION;
}

void controlar_jugador(Personaje& p, Entrada& e) {
    // --- GUARDIA: mantener la flecha contraria a hacia donde miras ---
    p.guardia = (p.dir == 1) ? (e.izq && !e.der) : (e.der && !e.izq);

    // --- DOBLE TOQUE hacia atrás: paso rápido ---
    {
        bool atras = p.guardia;
        if (e.atras_timer > 0) e.atras_timer--;
        if (atras && !e.atras_prev) {
            if (e.atras_timer > 0) { e.retroceso = true; e.atras_timer = 0; }
            else e.atras_timer = DOBLE_TOQUE;
        }
        e.atras_prev = atras;
    }

    // --- EN EL AIRE: golpe o patada aérea (uno por salto) ---
    if (p.estado == JUMPING && !p.en_suelo) {
        e.retroceso = false;
        if (p.aire_atq == 0) {
            if (e.puno > 0)        { e.puno = 0;   iniciar_ataque_aereo(p, 1); }
            else if (e.patada > 0) { e.patada = 0; iniciar_ataque_aereo(p, 2); }
        }
        return;
    }

    // --- COMBO: si el ataque conectó, el siguiente botón lo encadena ---
    if (puede_encadenar(p)) {
        // Cancelar el ataque que conectó en el ESPECIAL (si hay energía)
        if (e.especial > 0 && puede_especial(p, true)) { e.especial = 0; iniciar_especial(p); return; }
        if (e.puno > 0)        { e.puno = 0;   iniciar_ataque(p, PUNCHING, 4, true, e.abajo); return; }
        else if (e.patada > 0) { e.patada = 0; iniciar_ataque(p, KICKING, 4, true, e.abajo);  return; }
    }
    if (!puede_actuar(p)) { e.retroceso = false; return; }

    p.vx = 0;
    if (e.retroceso) {                                   // paso rápido hacia atrás
        e.retroceso = false;
        if (p.cooldown == 0 && !e.abajo) { iniciar_retroceso(p); return; }
    }
    if (e.abajo) {                                       // agachado: no se mueve, pero sí ataca
        cambiar_estado(p, DUCKING);
        if (e.agarre > 0 && p.cooldown == 0) { e.agarre = 0; iniciar_agarre(p); }
        else if (e.puno > 0 && p.cooldown == 0)   { e.puno = 0;   iniciar_ataque(p, PUNCHING, 4, false, true); }
        else if (e.patada > 0 && p.cooldown == 0) { e.patada = 0; iniciar_ataque(p, KICKING, 4, false, true); }
        return;
    }
    float v = VEL_CAMINAR * vel_total(p);
    if (e.der && !e.izq)      { p.vx =  v; cambiar_estado(p, WALKING); }
    else if (e.izq && !e.der) { p.vx = -v; cambiar_estado(p, WALKING); }
    else                      { cambiar_estado(p, IDLE); }

    if (e.salto > 0) {
        e.salto = 0;
        iniciar_salto(p);
    } else if (e.especial > 0 && puede_especial(p)) {
        e.especial = 0;
        iniciar_especial(p);
    } else if (e.agarre > 0 && p.cooldown == 0) {
        e.agarre = 0;
        iniciar_agarre(p);
    } else if (e.puno > 0 && p.cooldown == 0) {
        e.puno = 0;
        iniciar_ataque(p, PUNCHING, 4);
    } else if (e.patada > 0 && p.cooldown == 0) {
        e.patada = 0;
        iniciar_ataque(p, KICKING, 4);
    }
}

// ============================================================================
// 8. INTELIGENCIA ARTIFICIAL (CPU)
//    Usa las MISMAS reglas que el jugador. Decide mejor que antes:
//     1) ESQUIVA: se agacha ante un golpe, salta hacia atrás ante una patada
//        y se agacha ante las tarjetas de kpop.
//     2) CASTIGA: contraataca cuando el rival falla o termina un ataque.
//     3) ANTI-AEREO: recibe con un golpe al rival que cae de un salto.
//     4) COMBOS: si su golpe conecta, encadena el siguiente.
//     5) DISTANCIA: avanza, espera y retrocede para tantear el alcance.
// ============================================================================
enum Plan { PLAN_NINGUNO, PLAN_AGACHAR, PLAN_SALTO_ATRAS, PLAN_BLOQUEAR,
            PLAN_AVANZAR, PLAN_RETROCEDER, PLAN_ESPERAR };

struct Dificultad {
    const char* nombre;
    int   reaccion;      // % por frame de reaccionar a una amenaza
    int   agresividad;   // % por frame de atacar estando en rango
    int   pausa_max;     // frames extra entre ataques
    float vel;
    bool  esquiva, castiga, antiaereo;
    int   combo;         // % por frame de encadenar un combo cuando puede
    int   bloqueo;       // % de las reacciones que son un bloqueo (en vez de esquivar)
    int   acierto;       // % de veces que elige la guardia correcta (de pie / agachado)
};
const Dificultad DIFICULTADES[3] = {
    { "FACIL",    4,  5, 60, 0.75f, false, false, false,  0,  0,  0 },
    { "NORMAL",  12, 10, 30, 0.95f, true,  true,  false, 15, 50, 65 },
    { "DIFICIL", 40, 22, 12, 1.00f, true,  true,  true,  40, 55, 90 }
};

struct CerebroIA { int nivel; Plan plan; int plan_frames; bool bloq_bajo; };

// Elige el ataque: la patada baja rompe la guardia de pie del rival y la diagonal
// (si la CPU es Andres) rompe la guardia en cuclillas.
void ia_atacar(Personaje& ia, const Personaje& rival, float dist, const Dificultad& d) {
    int pausa = rand() % (d.pausa_max + 1);
    bool guarda_de_pie = rival.guardia && rival.en_suelo && !agachado(rival);
    bool guarda_agachado = rival.guardia && rival.en_suelo && agachado(rival);

    // El AGARRE le gana a la guardia: si el rival se cubre y está cerca, intenta agarrarlo
    if (rival.guardia && rival.en_suelo && dist <= ANCHO_CUERPO + ATQ_AGARRE.alcance - 6
        && rand() % 100 < 45) {
        iniciar_agarre(ia);
        return;
    }

    Estado tipo;
    bool agach = false;
    if (guarda_de_pie && ia.atq_patada.bajo && rand() % 100 < 75)         tipo = KICKING;
    else if (guarda_agachado && !ia.atq_patada.bajo && rand() % 100 < 80) tipo = KICKING;
    else if (dist <= dist_puno(ia) && rand() % 100 < 55)                  tipo = PUNCHING;
    else                                                                  tipo = KICKING;
    // A veces usa las versiones agachadas (golpe rápido / barrido)
    if (tipo == KICKING && dist <= ANCHO_CUERPO + ia.atq_barrido.alcance && rand() % 100 < 25) agach = true;
    else if (tipo == PUNCHING && rand() % 100 < 20) agach = true;
    iniciar_ataque(ia, tipo, pausa, false, agach);
}

void controlar_ia(Personaje& ia, const Personaje& rival, CerebroIA& c,
                  const Tarjeta* tarjetas, int mi_dueno) {
    if (ia.estado == HIT) c.plan = PLAN_NINGUNO;
    // La guardia sigue activa mientras dure el plan de bloqueo (incluso en el aturdimiento del bloqueo)
    ia.guardia = (c.plan == PLAN_BLOQUEAR && c.plan_frames > 0);

    const Dificultad& d = DIFICULTADES[c.nivel];
    float dx = rival.x - ia.x;
    float dist = fabs(dx);
    int hacia = (dx >= 0) ? 1 : -1;
    float dpuno = dist_puno(ia), dpatada = dist_patada(ia);

    // --- COMBO: encadenar el siguiente golpe si el actual conectó ---
    if (puede_encadenar(ia) && rand() % 100 < d.combo) {
        Estado tipo = (dist <= dpuno && rand() % 2 == 0) ? PUNCHING : KICKING;
        iniciar_ataque(ia, tipo, 0, true);
        return;
    }
    // --- EN EL AIRE: si está saltando cerca del rival, ataca en el aire ---
    if (ia.estado == JUMPING && !ia.en_suelo) {
        if (ia.aire_atq == 0 && dist <= 95 && rand() % 100 < 25) iniciar_ataque_aereo(ia, rand() % 2 ? 1 : 2);
        return;
    }
    if (!puede_actuar(ia)) return;

    float vel = VEL_CAMINAR * vel_total(ia) * d.vel;
    bool arrinconada = (hacia == 1 && ia.x < 90) || (hacia == -1 && ia.x > ANCHO_VENTANA - 90);
    ia.vx = 0;
    ia.guardia = false;                  // se activa abajo si el plan es bloquear

    bool rival_ataca = (rival.estado == PUNCHING || rival.estado == KICKING ||
                        (rival.estado == ESPECIAL && datos_esp(rival.esp).dano > 0));
    const DatosAtaque& da = datos_de(rival, rival.estado);   // solo vale si rival_ataca

    // --- 1) AMENAZAS: el rival empieza un ataque que me alcanzaría ---
    if (d.esquiva && rival_ataca && c.plan != PLAN_AGACHAR && c.plan != PLAN_SALTO_ATRAS
        && c.plan != PLAN_BLOQUEAR
        && rival.frame_timer <= da.frame_fin
        && dist <= ANCHO_CUERPO + da.alcance + 15
        && rand() % 100 < d.reaccion) {
        int dur = da.duracion - rival.frame_timer + 2;
        if (rand() % 100 < d.bloqueo) {
            // Bloquear: a veces se equivoca de guardia (de pie vs agachado)
            bool correcto = rand() % 100 < d.acierto;
            c.plan = PLAN_BLOQUEAR;
            c.bloq_bajo = correcto ? da.bajo : !da.bajo;
            c.plan_frames = dur;
        } else if (rival.estado == PUNCHING) {
            c.plan = PLAN_AGACHAR;                   // el golpe pasa por encima
            c.plan_frames = dur;
        } else if (!da.bajo) {
            c.plan = PLAN_BLOQUEAR;                  // patada alta/diagonal: se frena de pie
            c.bloq_bajo = false;
            c.plan_frames = dur;
        } else if (rand() % 100 < 70) {
            c.plan = PLAN_SALTO_ATRAS;               // la patada baja pasa por debajo
        }
    }
    // El rival intenta un agarre cerca: lo esquiva saltando hacia atrás
    if (d.esquiva && rival.estado == AGARRE && c.plan == PLAN_NINGUNO && rival.frame_timer <= 6
        && dist <= ANCHO_CUERPO + ATQ_AGARRE.alcance + 20 && rand() % 100 < d.reaccion) {
        c.plan = PLAN_SALTO_ATRAS;
    }
    // El rival viene saltando con un ataque aéreo: lo bloquea de pie
    if (d.esquiva && rival.estado == JUMPING && rival.aire_atq > 0 && !rival.golpe_aplicado
        && c.plan == PLAN_NINGUNO && dist <= 110 && rand() % 100 < d.reaccion / 2 + 5) {
        c.plan = PLAN_BLOQUEAR;
        c.bloq_bajo = false;
        c.plan_frames = 14;
    }
    if (d.esquiva && c.plan == PLAN_NINGUNO) {
        for (int i = 0; i < MAX_TARJETAS; i++) {     // tarjetas que vienen hacia mí
            const Tarjeta& t = tarjetas[i];
            if (!t.activa || t.dueno == mi_dueno) continue;
            float dxc = ia.x - t.x;
            if (dxc * t.vx > 0 && fabs(dxc) < 220 && fabs(dxc) > 20 && rand() % 100 < d.reaccion) {
                c.plan_frames = (int)(fabs(dxc) / fabs(t.vx)) + 5;
                if (t.tipo == 1) {                  // onda sísmica (baja): se bloquea agachado
                    c.plan = PLAN_BLOQUEAR;
                    c.bloq_bajo = (rand() % 100 < d.acierto + 10);
                } else if (rand() % 100 < d.bloqueo / 2) {
                    c.plan = PLAN_BLOQUEAR; c.bloq_bajo = false;
                } else {
                    c.plan = PLAN_AGACHAR;
                }
                break;
            }
        }
    }
    if (c.plan == PLAN_BLOQUEAR) {
        if (c.plan_frames > 0) {
            c.plan_frames--;
            ia.guardia = true;
            cambiar_estado(ia, c.bloq_bajo ? DUCKING : IDLE);
            return;
        }
        c.plan = PLAN_NINGUNO;
    }
    if (c.plan == PLAN_AGACHAR) {
        if (c.plan_frames > 0) { c.plan_frames--; cambiar_estado(ia, DUCKING); return; }
        c.plan = PLAN_NINGUNO;
    }
    if (c.plan == PLAN_SALTO_ATRAS) {
        c.plan = PLAN_NINGUNO;
        if (!arrinconada && ia.cooldown == 0 && rand() % 100 < 40) { iniciar_retroceso(ia); return; }   // a veces prefiere el paso atrás
        ia.vx = (arrinconada ? hacia : -hacia) * vel;
        iniciar_salto(ia);
        return;
    }

    // --- 2) CASTIGO: el rival quedó vulnerable (falló, terminó o fue bloqueado) ---
    bool rival_vulnerable = (rival.estado == RECOVERY) ||
                            (rival_ataca && rival.frame_timer > da.frame_fin);
    if (d.castiga && rival_vulnerable && ia.cooldown == 0 && dist <= dpatada
        && rand() % 100 < 55 + d.reaccion / 2) {
        ia_atacar(ia, rival, dist, d);
        return;
    }

    // --- 3) ANTI-AEREO ---
    if (d.antiaereo && !rival.en_suelo && rival.vy > 0 && (SUELO_Y - rival.y) < 120
        && dist <= dpuno + 15 && ia.cooldown == 0 && rand() % 100 < d.reaccion + 20) {
        iniciar_ataque(ia, PUNCHING, rand() % (d.pausa_max + 1));
        return;
    }

    // --- ESPECIAL: cada personaje usa el suyo con su propia lógica ---
    if (puede_especial(ia)) {
        int chance = d.agresividad / 4 + 1;          // % por frame (fácil 2, normal 3, difícil 6)
        bool usar = false;
        switch (ia.esp) {
            case ESP_TARJETAS:
            case ESP_ONDA:      usar = dist > dpatada + 20 && rand() % 100 < chance; break;
            case ESP_UPPERCUT:  usar = ((!rival.en_suelo && dist <= 90) || dist <= dpuno) && rand() % 100 < chance * 2; break;
            case ESP_TORNADO:   usar = dist <= 85 && rand() % 100 < chance; break;
            case ESP_EMBESTIDA: usar = dist > 90 && dist < 230 && rand() % 100 < chance; break;
            case ESP_ESTOCADA:  usar = dist > 90 && dist < 240 && rand() % 100 < chance; break;
            case ESP_VOLADORA:  usar = dist > 110 && dist < 260 && rand() % 100 < chance; break;
            case ESP_BUFF_FURIA: usar = rand() % 100 < chance; break;
            case ESP_BUFF_CURA: usar = ia.salud < ia.salud_max * 6 / 10 && rand() % 100 < chance * 2; break;
            default: break;
        }
        if (usar) { iniciar_especial(ia); return; }
    }

    // --- Salto de ataque: de vez en cuando entra saltando hacia el rival ---
    if (dist > 120 && dist < 220 && rand() % 1000 < d.agresividad / 2) {
        ia.vx = hacia * vel;
        iniciar_salto(ia);
        return;
    }

    // --- 4) JUEGO NEUTRAL ---
    if (c.plan_frames > 0) c.plan_frames--; else c.plan = PLAN_NINGUNO;

    if (dist > dpatada + 36) {
        c.plan = PLAN_AVANZAR; c.plan_frames = 2;
    } else if (dist > dpatada) {
        if (c.plan == PLAN_NINGUNO) {
            int r = rand() % 100;
            c.plan = (r < 55) ? PLAN_AVANZAR : (r < 80) ? PLAN_ESPERAR : PLAN_RETROCEDER;
            c.plan_frames = 6 + rand() % 12;
        }
    } else {
        if (ia.cooldown == 0 && rand() % 100 < d.agresividad) {
            ia_atacar(ia, rival, dist, d);
            return;
        }
        if (c.plan == PLAN_NINGUNO) {
            int r = rand() % 100;
            c.plan = (r < 50) ? PLAN_ESPERAR : (r < 80) ? PLAN_RETROCEDER : PLAN_AVANZAR;
            c.plan_frames = 5 + rand() % 6;
        }
    }

    if (c.plan == PLAN_RETROCEDER && arrinconada) c.plan = PLAN_ESPERAR;
    if (c.plan == PLAN_AVANZAR && dist < 55)       c.plan = PLAN_ESPERAR;

    if (c.plan == PLAN_AVANZAR)         { ia.vx =  hacia * vel; cambiar_estado(ia, WALKING); }
    else if (c.plan == PLAN_RETROCEDER) { ia.vx = -hacia * vel; cambiar_estado(ia, WALKING); }
    else                                { cambiar_estado(ia, IDLE); }
}

// ============================================================================
// 9. DIBUJO GEOMÉTRICO DE PERSONAJES
//    Coordenadas locales: dx = px hacia adelante (según la mirada), h = altura
//    sobre los pies. g_esc permite dibujar a escala (tarjetas de selección).
// ============================================================================
float g_esc = 1.0f;
float g_cos = 1.0f, g_sin = 0.0f;      // rotación del cuerpo (caída del K.O.): 0 = de pie, 90 = tendido

// Convierte coordenadas locales (dx hacia adelante, h altura) a pantalla.
// Con g_sin > 0 todo el cuerpo gira hacia atrás hasta quedar acostado.
int px_(const Personaje& p, float dx, float h) {
    float adelante = dx * g_cos - h * g_sin;
    return (int)(p.x + adelante * p.dir * g_esc);
}
int py_(const Personaje& p, float dx, float h) {
    float arriba = dx * g_sin + h * g_cos + 14.0f * g_sin;
    return (int)(p.y - arriba * g_esc);
}
int esc_i(float v) { int r = (int)(v * g_esc + 0.5f); return r < 1 ? 1 : r; }

void rect_local(const Personaje& p, float dx1, float h1, float dx2, float h2, const Color& c) {
    gfx_color(c);
    gfx_rect_lleno(px_(p, dx1, h1), py_(p, dx1, h1), px_(p, dx2, h2), py_(p, dx2, h2));
}

void circulo_local(const Personaje& p, float dx, float h, int r, const Color& c) {
    gfx_color(c);
    gfx_circ_lleno(px_(p, dx, h), py_(p, dx, h), esc_i((float)r));
}

void linea_local(const Personaje& p, float dx1, float h1, float dx2, float h2,
                 int grosor, const Color& c) {
    gfx_color(c);
    int x1 = px_(p, dx1, h1), y1 = py_(p, dx1, h1);
    int x2 = px_(p, dx2, h2), y2 = py_(p, dx2, h2);
    int g = esc_i((float)grosor);
    for (int k = -g / 2; k <= g / 2; k++) {
        gfx_linea(x1 + k, y1, x2 + k, y2);
        gfx_linea(x1, y1 + k, x2, y2 + k);
    }
}

void cruz_local(const Personaje& p, float dx, float h, float s, const Color& c) {
    rect_local(p, dx - s, h - s / 3, dx + s, h + s / 3, c);
    rect_local(p, dx - s / 3, h - s, dx + s / 3, h + s, c);
}

void dibujar_pierna(const Personaje& p, float dx, float alza, float alto_pierna) {
    rect_local(p, dx, 6 + alza, dx + 15, alto_pierna, p.pal.pantalon);   // pantalón baggy
    rect_local(p, dx, alza, dx + 19, 6 + alza, p.pal.zapato);
}

void dibujar_brazo(const Personaje& p, float x0, float h0, float x1, float h1) {
    float xm = interpola(x0, x1, 0.4f), hm = interpola(h0, h1, 0.4f);
    linea_local(p, x0, h0, xm, hm, 9, p.pal.camisa);
    linea_local(p, xm, hm, x1, h1, 7, p.pal.piel);
    circulo_local(p, x1, h1, 5, p.pal.piel);
}

// 0 = recogido, 1 = totalmente extendido (preparación -> activo -> recuperación)
float extension_ataque(const Personaje& p) {
    const DatosAtaque& d = datos_de(p, p.estado);
    float t = (float)p.frame_timer;
    if (t < d.frame_ini) return t / d.frame_ini;
    if (t <= d.frame_fin) return 1.0f;
    float r = 1.0f - (t - d.frame_fin) / (float)(d.duracion - d.frame_fin);
    return r < 0 ? 0 : r;
}

// Cabeza. Orden: pelo de atrás -> rostro -> pelo de adelante -> barba ->
// diadema -> ojo/gafas -> cejas.
void dibujar_cabeza(const Personaje& p, float cx, float hc, bool golpeado) {
    const Paleta& pal = p.pal;
    float fx = cx + 2, fh = hc - 2;                    // centro del rostro

    // --- Pelo de atrás / volumen ---
    if (p.pelo == PELO_CRESPO) {
        circulo_local(p, cx - 1, hc + 1, 14, pal.pelo);
        const int ang[7] = { 55, 80, 105, 130, 155, 185, 215 };
        for (int i = 0; i < 7; i++) {
            float a = ang[i] * RAD;
            circulo_local(p, cx + 13 * cos(a), hc + 13 * sin(a), 8, pal.pelo);
        }
        Color claro = aclarar(pal.pelo, 28);
        for (int i = 0; i < 7; i++) {
            float a = (ang[i] + 12) * RAD;
            circulo_local(p, cx + 14 * cos(a), hc + 14 * sin(a), 2, claro);
        }
    } else if (p.pelo == PELO_ONDULADO) {
        circulo_local(p, cx - 1, hc + 2, 13, pal.pelo);
        for (int i = 0; i < 4; i++)
            circulo_local(p, cx - 11 + (i % 2) * 3, hc + 4 - i * 5, 5, pal.pelo);
    } else if (p.pelo == PELO_CORTO) {
        circulo_local(p, cx, hc + 1, RADIO_CABEZA, pal.pelo);
    } else if (p.pelo == PELO_COLETA) {
        circulo_local(p, cx - 1, hc + 1, 13, pal.pelo);
        float bal = sin(p.frame_timer * 0.25f) * 3.0f;               // la coleta se balancea
        linea_local(p, cx - 10, hc + 4, cx - 18 - bal, hc - 8, 8, pal.pelo);
        linea_local(p, cx - 18 - bal, hc - 8, cx - 20 - bal * 1.5f, hc - 26, 7, pal.pelo);
    } else if (p.pelo == PELO_LARGO) {
        circulo_local(p, cx - 1, hc + 1, 13, pal.pelo);
        rect_local(p, cx - 15, hc - 34, cx - 2, hc + 4, pal.pelo);   // cortina de pelo por la espalda
    } else if (p.pelo == PELO_CRESTA) {
        // Costados rapados (tono de piel un poco más oscuro) y cresta por encima
        Color rapado = { pal.piel.r * 3 / 4, pal.piel.g * 3 / 4, pal.piel.b * 3 / 4 };
        circulo_local(p, cx, hc + 1, RADIO_CABEZA, rapado);
    } else {                                           // PELO_FLEQUILLO
        circulo_local(p, cx, hc, RADIO_CABEZA, pal.pelo);
    }

    // --- Rostro ---
    circulo_local(p, fx, fh, RADIO_CABEZA - 2, pal.piel);

    // --- Pelo de adelante ---
    if (p.pelo == PELO_CRESPO) {
        for (int i = 0; i < 3; i++) {
            float a = (40 + i * 22) * RAD;
            circulo_local(p, fx + 10.5f * cos(a), fh + 10.5f * sin(a), 4, pal.pelo);
        }
    } else if (p.pelo == PELO_ONDULADO) {
        const float zx[5] = { -3, 1, 5, 9, 13 };
        const float zh[5] = { 10, 5, 10, 5, 8 };
        for (int i = 0; i < 4; i++)
            linea_local(p, cx + zx[i], hc + zh[i], cx + zx[i + 1], hc + zh[i + 1], 5, pal.pelo);
    } else if (p.pelo == PELO_CORTO) {
        rect_local(p, cx - 9, hc + 7, cx + 11, hc + 12.5f, pal.pelo);
        rect_local(p, cx - 12, hc - 4, cx - 7, hc + 6, pal.pelo);
    } else if (p.pelo == PELO_COLETA) {
        rect_local(p, cx - 2, hc + 5, cx + 12, hc + 10, pal.pelo);   // flequillo de lado
        rect_local(p, cx + 9, hc - 1, cx + 12, hc + 5, pal.pelo);
        circulo_local(p, cx - 11, hc + 6, 4, pal.detalle);            // lazo
        circulo_local(p, cx - 7, hc + 9, 3, pal.detalle);
    } else if (p.pelo == PELO_LARGO) {
        rect_local(p, cx - 8, hc + 6, cx + 12, hc + 12.5f, pal.pelo);   // frente despejada (se ven las cejas)
        rect_local(p, cx - 8, hc - 28, cx - 1, hc - 12, pal.pelo);      // mechón sobre el cuello
    } else if (p.pelo == PELO_CRESTA) {
        rect_local(p, cx - 10, hc + 9, cx + 10, hc + 13, pal.pelo);     // base de la cresta
        const float sx[4] = { 8, 3, -2, -7 };
        const float sh[4] = { 9, 13, 12, 8 };
        for (int i = 0; i < 4; i++)                                      // púas
            linea_local(p, cx + sx[i], hc + 12, cx + sx[i] - 1, hc + 12 + sh[i], 5, pal.pelo);
    } else {
        rect_local(p, cx - 4, hc + 3, cx + 12, hc + 9, pal.pelo);        // flequillo tupido
        for (int i = 0; i < 4; i++) {
            float x0 = cx + i * 3.5f;
            rect_local(p, x0, hc - 2 + (i % 2) * 2, x0 + 2.5f, hc + 3, pal.pelo);
        }
    }

    // --- Barba ---
    if (p.barba == 1) {                                // media barba: mandíbula + bigote
        for (int i = 0; i < 6; i++) {
            float a = (-160 + i * 25) * RAD;
            circulo_local(p, fx + 9 * cos(a), fh + 9 * sin(a), 3, pal.barba);
        }
        rect_local(p, cx + 5, hc - 10, cx + 11, hc - 8, pal.barba);
    } else if (p.barba == 2) {                         // barba completa
        for (int i = 0; i < 12; i++) {
            float a = (-175 + i * 15) * RAD;
            circulo_local(p, fx + 8.5f * cos(a), fh + 8.5f * sin(a), 4, pal.barba);
        }
        rect_local(p, cx - 2, hc - 14, cx + 10, hc - 8, pal.barba);
        rect_local(p, cx + 4, hc - 9, cx + 12, hc - 7, pal.barba);      // bigote
    }

    // --- Diadema (karate) ---
    if (p.traje == TRAJE_KARATE) {
        rect_local(p, cx - 11, hc + 3, cx + 12, hc + 7, pal.detalle);
        linea_local(p, cx - 11, hc + 5, cx - 22, hc + 1, 3, pal.detalle);
        linea_local(p, cx - 11, hc + 5, cx - 21, hc - 6, 3, pal.detalle);
    }

    // --- Ojo y gafas ---
    Color marco = { 25, 25, 35 };
    if (p.gafas) circulo_local(p, cx + 6, hc - 4, 5, Color{205, 232, 245});   // vidrio
    circulo_local(p, cx + 6, hc - 4, 2, Color{15, 15, 15});                    // ojo
    if (p.gafas) {
        gfx_color(marco);
        gfx_circ(px_(p, cx + 6, hc - 4), py_(p, cx + 6, hc - 4), esc_i(5));
        linea_local(p, cx + 1, hc - 4, cx - 9, hc - 2, 2, marco);              // patilla
    }
    if (golpeado) circulo_local(p, cx + 7, hc - 10, 2, Color{120, 30, 30});

    // --- Cejas prominentes (se inclinan de rabia cuando está enfurecida) ---
    if (p.cejas) {
        if (p.furia) linea_local(p, cx + 2, hc + 7, cx + 11, hc + 2, 4, pal.pelo);
        else         linea_local(p, cx + 2, hc + 3.5f, cx + 11, hc + 4.5f, 4, pal.pelo);
    }
}

// Corazoncito para la pose de Isa-chan
void corazon_local(const Personaje& p, float dx, float h, const Color& c) {
    circulo_local(p, dx - 3, h + 2, 3, c);
    circulo_local(p, dx + 3, h + 2, 3, c);
    rect_local(p, dx - 5, h - 1, dx + 5, h + 2, c);
    rect_local(p, dx - 3, h - 4, dx + 3, h - 1, c);
    rect_local(p, dx - 1, h - 6, dx + 1, h - 4, c);
}

// Brazos de la pose de victoria de cada personaje (+ destellos dorados)
void dibujar_pose_victoria(const Personaje& p, float h_hombro, float h_cabeza, float alto_pierna) {
    float t = (float)p.frame_timer;
    switch (p.pose) {
        case POSE_ARRIBA:                                   // brazos en V
            dibujar_brazo(p, 2, h_hombro, 20, h_cabeza + 26);
            dibujar_brazo(p, -2, h_hombro, -12, h_cabeza + 26);
            break;
        case POSE_CADERA:                                   // manos en la cintura
            dibujar_brazo(p, 2, h_hombro, 22, alto_pierna + 14);
            dibujar_brazo(p, -2, h_hombro, -22, alto_pierna + 14);
            break;
        case POSE_FLEX:                                     // mostrando los bíceps
            dibujar_brazo(p, 2, h_hombro, 24, h_hombro - 2);
            dibujar_brazo(p, 24, h_hombro - 2, 24, h_hombro + 24);
            dibujar_brazo(p, -2, h_hombro, -24, h_hombro - 2);
            dibujar_brazo(p, -24, h_hombro - 2, -24, h_hombro + 24);
            break;
        case POSE_CRUZADOS:                                 // brazos cruzados, tranquilo
            dibujar_brazo(p, 2, h_hombro, -8, h_hombro - 14);
            dibujar_brazo(p, -2, h_hombro, 10, h_hombro - 16);
            break;
        case POSE_CORAZONES:                                // saludo con corazones que suben
            dibujar_brazo(p, 2, h_hombro, 18, h_cabeza + 22);
            dibujar_brazo(p, -2, h_hombro, -22, alto_pierna + 14);
            for (int i = 0; i < 3; i++)
                corazon_local(p, -18 + i * 18, h_cabeza + 14 + (float)(((int)t * 2 + i * 20) % 50), Color{255, 90, 150});
            break;
        case POSE_PUNO:                                     // puño al aire
            dibujar_brazo(p, 2, h_hombro, 14, h_cabeza + 30);
            dibujar_brazo(p, -2, h_hombro, -10, h_hombro - 14);
            break;
        case POSE_GAFAS:                                    // se acomoda las gafas
            dibujar_brazo(p, 2, h_hombro, 14, h_cabeza - 2);
            dibujar_brazo(p, -2, h_hombro, -22, alto_pierna + 14);
            break;
        default:                                            // POSE_DEDO: el profe señalando
            dibujar_brazo(p, 2, h_hombro, 16, h_cabeza + 26);
            linea_local(p, 16, h_cabeza + 26, 16, h_cabeza + 38, 3, p.pal.piel);
            dibujar_brazo(p, -2, h_hombro, -22, alto_pierna + 14);
            break;
    }
    for (int i = 0; i < 3; i++)                             // destellos dorados que parpadean
        if (((int)t / 6 + i) % 3) cruz_local(p, -26 + i * 26, h_cabeza + 6 + (i % 2) * 22, 3, Color{255, 230, 90});
}

// Globito de diálogo con una frase corta, centrado en cx
void dibujar_burbuja(int cx, int y, const string& s) {
    int w = 8 * (int)s.size() + 14;
    int x0 = cx - w / 2;
    if (x0 < 4) x0 = 4;
    if (x0 + w > ANCHO_VENTANA - 4) x0 = ANCHO_VENTANA - 4 - w;
    gfx_color(Color{255, 255, 255});
    gfx_rect_lleno(x0, y, x0 + w, y + 22);
    gfx_color(Color{0, 0, 0});
    gfx_rect(x0, y, x0 + w, y + 22);
    gfx_linea(cx - 6, y + 22, cx, y + 31);                  // colita del globo
    gfx_linea(cx + 6, y + 22, cx, y + 31);
    gfx_texto(x0 + 7, y + 4, s);
}

void dibujar_personaje(const Personaje& p0, int y_suelo = SUELO_Y, bool debug = false, float esc = 1.0f) {
    Personaje p = p0;                  // copia: aquí se aplica la "skin" de furia sin tocar el original
    g_esc = esc;
    if (p.furia) {
        p.pal.piel = Color{232, 96, 86};                                   // cara roja de enojo
        p.pal.camisa = Color{(p.pal.camisa.r + 210) / 2, p.pal.camisa.g / 2, p.pal.camisa.b / 2};
    }
    if (p.estado == VICTORIA)                                              // saltitos de celebración
        p.y -= (float)(fabs(sin(p.frame_timer * 0.18f)) * 6.0f);
    const Paleta& pal = p.pal;
    Estado e = p.estado;
    EspTipo es = p.esp;
    bool esp = (e == ESPECIAL);
    bool aire_p = (e == JUMPING && p.aire_atq == 1);       // golpe aéreo
    bool aire_k = (e == JUMPING && p.aire_atq == 2);       // patada aérea
    bool agach = agachado(p);
    bool guardando = (e == BLOCKING) || (p.guardia && (e == IDLE || e == WALKING || e == DUCKING));
    bool golpeado = (e == HIT || e == KO || e == LEVANTARSE);

    // K.O.: el cuerpo gira 90 grados hacia atrás en unos 16 frames
    if (e == LEVANTARSE) {                                  // se levanta: de acostado a de pie (6 frames en el piso)
        float t = (p.frame_timer - 6) / 16.0f;
        if (t > 1.0f) t = 1.0f;
        if (t < 0.0f) t = 0.0f;
        float ang = 90.0f * (1.0f - t * t) * RAD;
        g_cos = cos(ang); g_sin = sin(ang);
    } else if (e == KO) {
        float t = p.frame_timer / 16.0f;
        if (t > 1.0f) t = 1.0f;
        if (t < 0.0f) t = 0.0f;
        float ang = 90.0f * (1.0f - (1.0f - t) * (1.0f - t)) * RAD;
        g_cos = cos(ang); g_sin = sin(ang);
    } else {
        g_cos = 1.0f; g_sin = 0.0f;
    }

    float k = agach ? 0.5f : 1.0f;                      // agachado: piernas y torso a la mitad
    float alto_pierna = 45.0f * k;
    float alto_torso  = 40.0f * k;
    float h_cuello    = alto_pierna + alto_torso;
    float h_cabeza    = h_cuello + RADIO_CABEZA;
    float h_hombro    = h_cuello - 8.0f * k;

    float ext = 0.0f;                                   // 0 = recogido, 1 = extendido
    if (e == PUNCHING || e == KICKING || e == SHOOTING || e == ESPECIAL || e == AGARRE) ext = extension_ataque(p);
    else if (e == JUMPING && p.aire_atq > 0) { ext = p.aire_timer / 4.0f; if (ext > 1.0f) ext = 1.0f; }
    float inclin = golpeado ? -9.0f : (e == BLOCKING ? -4.0f : 0.0f);
    if (e == KICKING && p.patada_diag && !p.agachado_atq) inclin = -8.0f * ext;
    if (aire_k) inclin = -6.0f * ext;
    if (e == AGARRE) inclin = 6.0f * ext;
    if (e == RETROCESO) inclin = -6.0f;
    if (esp) {                                           // inclinación del cuerpo según el especial
        if (es == ESP_EMBESTIDA)        inclin = 10.0f;
        else if (es == ESP_ESTOCADA)    inclin = 8.0f * ext;
        else if (es == ESP_VOLADORA)    inclin = -8.0f * ext;
        else if (es == ESP_BUFF_FURIA)  inclin = -7.0f * ext;
        else if (es == ESP_UPPERCUT)    inclin = 4.0f * ext;
    }
    if (e == SHOOTING && es == ESP_ONDA) inclin = 8.0f * ext;
    float ox_cabeza = inclin * 1.2f;
    float ox_hombro = inclin * 0.9f;
    float osc = 0.0f;
    if (e == WALKING) osc = sin(p.frame_timer * 0.5f) * 7.0f;
    else if (e == RETROCESO) osc = sin(p.frame_timer * 0.9f) * 8.0f;
    else if (esp && (es == ESP_EMBESTIDA || es == ESP_ESTOCADA)) osc = sin(p.frame_timer * 0.9f) * 9.0f;  // corriendo

    // Sombra
    gfx_color(Color{20, 20, 20});
    gfx_rect_lleno((int)p.x - esc_i(24), y_suelo, (int)p.x + esc_i(24), y_suelo + 3);

    // Aura de furia (llamas que parpadean detrás del cuerpo)
    if (p.furia) {
        for (int i = 0; i < 7; i++) {
            float hh = 8 + i * 15;
            float fl = 4 + 4 * sin(p.frame_timer * 0.6f + i * 1.7f);
            Color llama = (i % 2) ? Color{255, 90, 30} : Color{255, 190, 40};
            linea_local(p, -19 - fl, hh, -17, hh + 16, 3, llama);
            linea_local(p, 19 + fl, hh, 17, hh + 16, 3, llama);
        }
    }

    // Líneas de velocidad / polvo detrás del cuerpo en los especiales de carrera y de vuelo
    if (esp && (es == ESP_EMBESTIDA || es == ESP_ESTOCADA || es == ESP_VOLADORA) && ext > 0.2f) {
        Color vel = (es == ESP_EMBESTIDA) ? Color{170, 150, 120} : Color{190, 230, 255};
        for (int i = 0; i < 4; i++) {
            float hh = 12 + i * 20;
            linea_local(p, -22 - i * 5, hh, -46 - i * 8, hh, 2, vel);
        }
    }

    // ---- PIERNAS ----
    if (e == KICKING || (esp && es == ESP_VOLADORA) || aire_k) {
        dibujar_pierna(p, -10, 0, alto_pierna);                        // pierna de apoyo / atrás
        float alc, pie_h;
        if (e == KICKING) {
            alc = (float)datos_de(p, KICKING).alcance;
            pie_h = p.agachado_atq ? 6.0f : (p.patada_diag ? 82.0f : 30.0f);   // barrido: pegado al piso
        } else if (aire_k) {
            alc = (float)ATQ_AIRE_PAT.alcance;
            pie_h = 12.0f;                                                     // patada aérea hacia abajo
        } else {
            alc = (float)datos_esp(ESP_VOLADORA).alcance;
            pie_h = 38.0f;
        }
        float pie_dx = 20.0f + alc - 6.0f;                             // coincide con la hitbox
        float fx = interpola(10.0f, pie_dx, ext);
        float fh = interpola(5.0f, pie_h, ext);
        linea_local(p, 4, alto_pierna - 6, fx, fh, 13, pal.pantalon);
        circulo_local(p, fx, fh, 6, pal.zapato);
    } else if (e == JUMPING) {
        dibujar_pierna(p, -21, 0, alto_pierna);
        dibujar_pierna(p, 2, 8, alto_pierna);
    } else {
        dibujar_pierna(p, -15 + osc, 0, alto_pierna);
        dibujar_pierna(p, 0 - osc, 0, alto_pierna);
    }
    rect_local(p, -15, alto_pierna - 5, 15, alto_pierna, pal.pantalon);   // cintura

    // ---- TORSO ----
    const int N = 8;
    for (int i = 0; i < N; i++) {
        float h1 = alto_pierna + alto_torso * i / N;
        float h2 = alto_pierna + alto_torso * (i + 1) / N + 1;
        float off = inclin * (i + 0.5f) / N;
        rect_local(p, -13 + off, h1, 13 + off, h2, pal.camisa);
    }
    rect_local(p, -4 + inclin, h_cuello - 3, 4 + inclin, h_cuello + 3, pal.piel);   // cuello
    if (p.traje == TRAJE_KARATE) {                                    // kimono: cuello en V y cinturón negro
        linea_local(p, 4 + inclin, h_cuello, 0 + inclin * 0.8f, h_cuello - 14 * k, 3, pal.piel);
        linea_local(p, -4 + inclin, h_cuello, 0 + inclin * 0.8f, h_cuello - 14 * k, 3, pal.piel);
        Color cinto = { 20, 20, 20 };
        rect_local(p, -15, alto_pierna - 2, 15, alto_pierna + 5, cinto);
        rect_local(p, -3, alto_pierna - 14, 3, alto_pierna - 1, cinto);
    }

    // ---- BRAZO TRASERO ----
    if (e == VICTORIA) { /* los dos brazos de la pose se dibujan junto con el delantero */ }
    else if (guardando)                      dibujar_brazo(p, ox_hombro - 2, h_hombro, 9, h_cabeza - 14 * k);   // guardia
    else if (e == PUNCHING || e == SHOOTING || aire_p) dibujar_brazo(p, ox_hombro - 2, h_hombro, 10, h_hombro - 14 * k);
    else if (e == AGARRE)                    dibujar_brazo(p, ox_hombro - 2, h_hombro, interpola(8.0f, 14.0f + ATQ_AGARRE.alcance, ext), h_hombro - 14 * k);
    else if (esp && es == ESP_TORNADO)       dibujar_brazo(p, ox_hombro - 2, h_hombro, -18 - 30 * ext, h_hombro);
    else if (esp && (es == ESP_BUFF_FURIA || es == ESP_BUFF_CURA))
                                             dibujar_brazo(p, ox_hombro - 2, h_hombro, -12, h_cabeza + 14 + 12 * ext);
    else if (esp && es == ESP_VOLADORA)      dibujar_brazo(p, ox_hombro - 2, h_hombro, -18, h_hombro + 8);
    else if (esp && es == ESP_EMBESTIDA)     dibujar_brazo(p, ox_hombro - 2, h_hombro, 16, h_hombro - 8);
    else if (esp && (es == ESP_UPPERCUT || es == ESP_ESTOCADA))
                                             dibujar_brazo(p, ox_hombro - 2, h_hombro, 8, h_hombro - 12 * k);
    else if (golpeado)                       dibujar_brazo(p, ox_hombro - 2, h_hombro, -16, h_hombro + 2);
    else                                     dibujar_brazo(p, ox_hombro - 2, h_hombro, -16 - osc * 0.8f, h_hombro - 26 * k);

    // ---- CABEZA ----
    dibujar_cabeza(p, ox_cabeza, h_cabeza, golpeado);

    // ---- BRAZO DELANTERO ----
    if (e == VICTORIA) {
        dibujar_pose_victoria(p, h_hombro, h_cabeza, alto_pierna);
    } else if (guardando) {
        dibujar_brazo(p, ox_hombro + 2, h_hombro, 16, h_cabeza - 2 * k);   // antebrazos frente a la cara
    } else if (e == PUNCHING || e == SHOOTING || aire_p) {
        float alc;
        if (e == SHOOTING)  alc = (es == ESP_ONDA) ? 30.0f : 34.0f;
        else if (aire_p)    alc = 20.0f + ATQ_AIRE_PUNO.alcance - 4.0f;
        else                alc = 20.0f + datos_de(p, PUNCHING).alcance - 4.0f;
        float fxa = interpola(10.0f, alc, ext);
        float hf = (e == SHOOTING && es == ESP_ONDA) ? interpola(h_hombro, 8.0f, ext) : h_hombro;   // la onda: puño al piso
        dibujar_brazo(p, ox_hombro + 2, h_hombro, fxa, hf);
        if (e == SHOOTING && es == ESP_TARJETAS && p.frame_timer < ATQ_TARJETA.frame_ini) {   // tarjeta en la mano
            rect_local(p, fxa + 3, h_hombro - 7, fxa + 10, h_hombro + 7, Color{255, 255, 255});
            rect_local(p, fxa + 4, h_hombro - 5, fxa + 9, h_hombro + 5, Color{255, 120, 180});
        }
    } else if (e == AGARRE) {                                            // ambos brazos al frente para agarrar
        dibujar_brazo(p, ox_hombro + 2, h_hombro, interpola(10.0f, 20.0f + ATQ_AGARRE.alcance, ext), h_hombro - 6 * k);
    } else if (esp && es == ESP_UPPERCUT) {                              // puño ascendente con llama
        float fy = h_hombro + 12.0f + 62.0f * ext;
        dibujar_brazo(p, ox_hombro + 2, h_hombro, 14.0f + 6.0f * ext, fy);
        if (ext > 0.4f) {
            circulo_local(p, 20, fy + 4, 8, Color{255, 140, 30});
            circulo_local(p, 20, fy + 4, 4, Color{255, 230, 120});
        }
    } else if (esp && es == ESP_ESTOCADA) {
        float fxa = interpola(10.0f, 20.0f + datos_esp(ESP_ESTOCADA).alcance - 4.0f, ext);
        dibujar_brazo(p, ox_hombro + 2, h_hombro, fxa, h_hombro - 4 * k);
    } else if (esp && es == ESP_TORNADO) {
        dibujar_brazo(p, ox_hombro + 2, h_hombro, 18 + 30 * ext, h_hombro);
    } else if (esp && es == ESP_EMBESTIDA) {
        dibujar_brazo(p, ox_hombro + 2, h_hombro, 24, h_hombro - 4);
    } else if (esp && es == ESP_VOLADORA) {
        dibujar_brazo(p, ox_hombro + 2, h_hombro, 14, h_hombro + 14);
    } else if (esp && (es == ESP_BUFF_FURIA || es == ESP_BUFF_CURA)) {
        dibujar_brazo(p, ox_hombro + 2, h_hombro, 12, h_cabeza + 14 + 12 * ext);
    } else if (golpeado) {
        dibujar_brazo(p, ox_hombro + 2, h_hombro, -8, h_hombro - 8);
    } else {
        dibujar_brazo(p, ox_hombro + 2, h_hombro, 16 + osc * 0.8f, h_hombro - 26 * k);
    }

    // ---- EFECTOS DE LOS ESPECIALES ----
    if (esp && es == ESP_TORNADO && p.frame_timer >= datos_esp(es).frame_ini && p.frame_timer <= datos_esp(es).frame_fin) {
        float a0 = p.frame_timer * 55.0f * RAD;                           // aspas girando
        for (int i = 0; i < 4; i++) {
            float a = a0 + i * 90.0f * RAD;
            linea_local(p, 0, 55, 62 * cos(a), 55 + 40 * sin(a), 3, (i % 2) ? Color{255, 255, 255} : Color{170, 220, 255});
        }
        gfx_color(Color{200, 235, 255});
        gfx_circ(px_(p, 0, 55), py_(p, 0, 55), esc_i(60));
    }
    if (esp && es == ESP_EMBESTIDA && p.frame_timer >= 2 && p.frame_timer <= datos_esp(es).frame_fin + 2) {
        gfx_color(Color{255, 220, 60});                                   // brillo de la armadura
        gfx_circ(px_(p, 0, 52), py_(p, 0, 52), esc_i(38));
        gfx_circ(px_(p, 0, 52), py_(p, 0, 52), esc_i(34));
    }
    if (esp && es == ESP_BUFF_FURIA) {                                    // ondas rojas del rugido
        int r = (p.frame_timer % 14) * 5 + 8;
        gfx_color(Color{255, 70, 50});
        gfx_circ(px_(p, 0, 50), py_(p, 0, 50), esc_i((float)r));
        gfx_circ(px_(p, 0, 50), py_(p, 0, 50), esc_i((float)r / 2));
    }
    if (esp && es == ESP_BUFF_CURA) {                                     // cruces verdes que suben
        for (int i = 0; i < 3; i++)
            cruz_local(p, -16 + i * 16, 15 + (float)((p.frame_timer * 3 + i * 25) % 90), 4, Color{60, 220, 90});
        gfx_color(Color{120, 255, 150});
        gfx_circ(px_(p, 0, 50), py_(p, 0, 50), esc_i((float)((p.frame_timer % 12) * 4 + 10)));
    }

    // Destellos al recibir un golpe
    if (e == HIT && (p.frame_timer / 2) % 2 == 0) {
        gfx_color(Color{255, 255, 255});
        gfx_linea(px_(p, 18, 70), py_(p, 18, 70), px_(p, 30, 76), py_(p, 30, 76));
        gfx_linea(px_(p, 18, 62), py_(p, 18, 62), px_(p, 32, 62), py_(p, 32, 62));
        gfx_linea(px_(p, 18, 54), py_(p, 18, 54), px_(p, 30, 48), py_(p, 30, 48));
    }

    // Escudo al bloquear (parpadea los primeros frames)
    if (e == BLOCKING && p.frame_timer < 6) {
        float hh = agach ? 38.0f : 72.0f;
        gfx_color((p.frame_timer % 2) ? Color{255, 255, 255} : Color{150, 210, 255});
        gfx_circ(px_(p, 26, hh), py_(p, 26, hh), esc_i(12));
        gfx_circ(px_(p, 26, hh), py_(p, 26, hh), esc_i(8));
    }

    // Cruces verdes al curarse (El Profe)
    if (p.regen_flash > 0) {
        float subida = (float)((p.frame_timer * 2) % 24);
        cruz_local(p, -14, h_cabeza + 12 + subida, 4, Color{60, 220, 90});
        cruz_local(p, 14, h_cabeza + 4 + subida, 3, Color{120, 255, 150});
    }

    // Invulnerable (levantándose / paso atrás): aro que parpadea; el paso atrás deja líneas de velocidad
    if (es_invulnerable(p) && p.frame_timer > 2 && (p.frame_timer / 2) % 2 == 0) {
        gfx_color(Color{255, 255, 255});
        gfx_circ(px_(p, 0, 50), py_(p, 0, 50), esc_i(46));
    }
    if (e == RETROCESO) {
        for (int i = 0; i < 3; i++)
            linea_local(p, 24 + i * 6, 16 + i * 24, 48 + i * 9, 16 + i * 24, 2, Color{190, 230, 255});
    }

    g_esc = 1.0f;
    g_cos = 1.0f; g_sin = 0.0f;
    if (debug) {
        Rect hu = obtener_hurtbox(p);
        gfx_color(Color{0, 120, 255});
        gfx_rect((int)hu.x1, (int)hu.y1, (int)hu.x2, (int)hu.y2);
        Rect hi;
        if (obtener_hitbox(p, hi)) {
            gfx_color(Color{255, 0, 0});
            gfx_rect((int)hi.x1, (int)hi.y1, (int)hi.x2, (int)hi.y2);
        }
    }
}

// Ciclo de poses para los menús (usa los mismos estados del combate)
void animar_vista(Personaje& p, int anim, int desfase) {
    int f = (anim + desfase) % 120;
    p.furia = (p.hab == HAB_FURIA) && f >= 80;            // Mafe muestra su skin enojada
    if (f < 40)       { p.estado = IDLE;     p.frame_timer = f; }
    else if (f < 60)  { p.estado = PUNCHING; p.frame_timer = (f - 40) * 14 / 20; }
    else if (f < 80)  {
        if (p.esp == ESP_NINGUNO) { p.estado = WALKING; p.frame_timer = f; }
        else {                                            // muestra el especial del personaje
            bool proyectil = (p.esp == ESP_TARJETAS || p.esp == ESP_ONDA);
            int dur = proyectil ? ATQ_TARJETA.duracion : datos_esp(p.esp).duracion;
            if (dur > 40) dur = 40;                       // la patada voladora dura más: se muestra recortada
            p.estado = proyectil ? SHOOTING : ESPECIAL;
            p.frame_timer = (f - 60) * dur / 20;
        }
    }
    else if (f < 104) { p.estado = KICKING;  p.frame_timer = (f - 80) * p.atq_patada.duracion / 24; }
    else              { p.estado = VICTORIA; p.frame_timer = f; }      // pose de victoria del personaje
}

// ============================================================================
// 10. ESCENARIOS (4 fondos)
// ============================================================================
void banda(int y1, int y2, const Color& c) { gfx_color(c); gfx_rect_lleno(0, y1, ANCHO_VENTANA, y2); }

void fondo_ciudad() {
    banda(0, 140, Color{25, 25, 70});
    banda(140, 220, Color{70, 40, 100});
    banda(220, 290, Color{140, 60, 100});
    banda(290, SUELO_Y, Color{200, 100, 80});
    for (int i = 0; i < 10; i++) {
        int x = i * 80;
        int h = 80 + ((i * 37) % 5) * 25;
        gfx_color(Color{20, 15, 45});
        gfx_rect_lleno(x + 4, SUELO_Y - h, x + 76, SUELO_Y);
        gfx_color(Color{240, 210, 90});
        for (int fy = SUELO_Y - h + 10; fy < SUELO_Y - 20; fy += 22)
            for (int fx = x + 14; fx < x + 66; fx += 20)
                if (((fx + fy) / 10) % 3 != 0) gfx_rect_lleno(fx, fy, fx + 8, fy + 10);
    }
    banda(SUELO_Y, ALTO_VENTANA, Color{70, 55, 45});
    banda(SUELO_Y, SUELO_Y + 4, Color{110, 90, 70});
    gfx_color(Color{50, 40, 32});
    for (int x = 0; x < ANCHO_VENTANA; x += 60) gfx_linea(x, SUELO_Y + 4, x - 30, ALTO_VENTANA);
}

void fondo_noche(int anim) {
    banda(0, 120, Color{5, 5, 25});
    banda(120, 220, Color{10, 10, 45});
    banda(220, 300, Color{20, 20, 70});
    banda(300, SUELO_Y, Color{35, 30, 90});
    for (unsigned i = 0; i < 70; i++) {
        int x = hash_num(i) % ANCHO_VENTANA;
        int y = hash_num(i + 100) % 260;
        if (((anim / (8 + (int)(i % 7))) + (int)i) % 5 == 0) continue;
        gfx_color(Color{255, 255, 235});
        int t = 1 + (int)(hash_num(i + 200) % 2);
        gfx_rect_lleno(x, y, x + t, y + t);
    }
    gfx_color(Color{245, 245, 205}); gfx_circ_lleno(650, 90, 34);
    gfx_color(Color{215, 215, 175}); gfx_circ_lleno(638, 82, 8); gfx_circ_lleno(662, 100, 6);
    for (int x = 0; x < ANCHO_VENTANA; x += 4) {
        int y1 = SUELO_Y - 130 - (int)(50 * sin(x * 0.011) + 25 * sin(x * 0.031 + 1));
        gfx_color(Color{28, 22, 70});  gfx_rect_lleno(x, y1, x + 4, SUELO_Y);
        int y2 = SUELO_Y - 60 - (int)(30 * sin(x * 0.017 + 2) + 15 * sin(x * 0.05));
        gfx_color(Color{16, 12, 44});  gfx_rect_lleno(x, y2, x + 4, SUELO_Y);
    }
    banda(SUELO_Y, ALTO_VENTANA, Color{35, 35, 58});
    banda(SUELO_Y, SUELO_Y + 4, Color{90, 90, 130});
    gfx_color(Color{25, 25, 42});
    for (int x = 0; x < ANCHO_VENTANA; x += 60) gfx_linea(x, SUELO_Y + 4, x - 30, ALTO_VENTANA);
}

void fondo_dojo() {
    banda(0, SUELO_Y, Color{225, 205, 160});
    banda(0, 40, Color{90, 50, 30});
    gfx_color(Color{150, 110, 70});
    for (int x = 0; x < ANCHO_VENTANA; x += 100) gfx_linea(x, 40, x, SUELO_Y);
    for (int y = 100; y < SUELO_Y; y += 80) gfx_linea(0, y, ANCHO_VENTANA, y);
    gfx_color(Color{190, 30, 35}); gfx_circ_lleno(400, 190, 70);
    gfx_color(Color{235, 215, 170}); gfx_circ_lleno(400, 190, 52);
    gfx_color(Color{190, 30, 35}); gfx_rect_lleno(392, 150, 408, 230);
    gfx_rect_lleno(360, 182, 440, 198);
    for (int i = 0; i < 2; i++) {
        int x = (i == 0) ? 130 : 670;
        gfx_color(Color{60, 40, 30}); gfx_linea(x, 40, x, 90);
        gfx_color(Color{220, 60, 40}); gfx_circ_lleno(x, 112, 24);
        gfx_color(Color{255, 190, 80}); gfx_circ_lleno(x, 112, 10);
    }
    gfx_color(Color{120, 30, 25});
    gfx_rect_lleno(0, 0, 36, SUELO_Y); gfx_rect_lleno(764, 0, ANCHO_VENTANA, SUELO_Y);
    banda(SUELO_Y, ALTO_VENTANA, Color{150, 100, 60});
    banda(SUELO_Y, SUELO_Y + 4, Color{190, 135, 85});
    gfx_color(Color{110, 70, 40});
    for (int y = SUELO_Y + 18; y < ALTO_VENTANA; y += 18) gfx_linea(0, y, ANCHO_VENTANA, y);
    for (int y = SUELO_Y + 4, f = 0; y < ALTO_VENTANA; y += 18, f++)
        for (int x = (f % 2) * 70; x < ANCHO_VENTANA; x += 140) gfx_linea(x, y, x, y + 18);
}

void fondo_playa(int anim) {
    banda(0, 160, Color{120, 200, 245});
    banda(160, 230, Color{165, 228, 250});
    gfx_color(Color{255, 250, 200}); gfx_circ_lleno(150, 90, 52);
    gfx_color(Color{255, 238, 130}); gfx_circ_lleno(150, 90, 40);
    for (int i = 0; i < 3; i++) {
        int x = ((i * 300 + anim / 3) % 1000) - 100;
        int y = 50 + i * 38;
        gfx_color(Color{255, 255, 255});
        gfx_circ_lleno(x, y, 16); gfx_circ_lleno(x + 20, y - 8, 20);
        gfx_circ_lleno(x + 44, y, 16); gfx_rect_lleno(x, y, x + 44, y + 16);
    }
    banda(230, 300, Color{35, 150, 205});
    banda(300, 340, Color{20, 115, 180});
    gfx_color(Color{235, 250, 255});
    for (int r = 0; r < 4; r++) {
        int base = 245 + r * 24;
        for (int x = 0; x < ANCHO_VENTANA; x += 40) {
            int y = base + (int)(3 * sin((x + anim * 2 + r * 35) * 0.08));
            gfx_linea(x, y, x + 22, y);
        }
    }
    banda(340, SUELO_Y, Color{238, 218, 155});
    for (int i = 0; i < 10; i++) {
        int bx = 690 + (int)(i * 1.5f), by = SUELO_Y - 8 - i * 20;
        gfx_color(Color{110, 75, 40}); gfx_rect_lleno(bx - 6, by - 20, bx + 6, by);
    }
    int tx = 705, ty = SUELO_Y - 8 - 200;
    const int ex[5] = { -65, -42, 0, 46, 68 };
    const int ey[5] = { 18, -22, -34, -20, 20 };
    gfx_color(Color{30, 140, 60});
    for (int i = 0; i < 5; i++)
        for (int k = -3; k <= 3; k++) {
            gfx_linea(tx + k, ty, tx + ex[i] + k, ty + ey[i] + 10);
            gfx_linea(tx, ty + k, tx + ex[i], ty + ey[i] + 10 + k);
        }
    gfx_color(Color{100, 65, 30}); gfx_circ_lleno(tx - 5, ty + 8, 6); gfx_circ_lleno(tx + 6, ty + 10, 6);
    banda(SUELO_Y, ALTO_VENTANA, Color{214, 190, 120});
    banda(SUELO_Y, SUELO_Y + 4, Color{240, 220, 160});
    gfx_color(Color{190, 165, 100});
    for (int x = 0; x < ANCHO_VENTANA; x += 70) gfx_linea(x, SUELO_Y + 20, x + 25, SUELO_Y + 20);
}

// Arena de lucha: gradas con público que salta, reflectores y cuerdas del ring
void fondo_arena(int anim) {
    banda(0, SUELO_Y, Color{28, 22, 48});
    gfx_color(Color{70, 60, 110});                                       // haces de los reflectores
    for (int i = 0; i < 5; i++) {
        int x = 80 + i * 160;
        gfx_linea(x, 0, x - 70, 230); gfx_linea(x, 0, x + 70, 230); gfx_linea(x, 0, x, 230);
    }
    for (int fila = 0; fila < 4; fila++) {                               // gradas con público
        int y = 110 + fila * 36;
        gfx_color(Color{22 + fila * 6, 18 + fila * 5, 40 + fila * 8});
        gfx_rect_lleno(0, y, ANCHO_VENTANA, y + 36);
        for (int x = 10 + (fila % 2) * 14; x < ANCHO_VENTANA; x += 28) {
            unsigned h = hash_num((unsigned)(x * 7 + fila * 131));
            int salto = (int)(3 * sin(x * 0.07 + anim * 0.12 * (1 + (int)(h % 3)) + fila));
            Color ropa = { 80 + (int)(h % 150), 60 + (int)((h >> 8) % 150), 80 + (int)((h >> 16) % 150) };
            gfx_color(Color{230, 190, 160}); gfx_circ_lleno(x, y + 10 + salto, 6);
            gfx_color(ropa);                 gfx_rect_lleno(x - 7, y + 17 + salto, x + 7, y + 36);
        }
    }
    gfx_color(Color{150, 150, 160});                                     // postes del ring
    gfx_rect_lleno(14, 240, 26, SUELO_Y); gfx_rect_lleno(774, 240, 786, SUELO_Y);
    const Color cuerdas[3] = { {220, 50, 50}, {240, 240, 240}, {60, 90, 220} };
    for (int i = 0; i < 3; i++) {
        int y = 265 + i * 38;
        gfx_color(cuerdas[i]);
        gfx_rect_lleno(26, y, 774, y + 4);
    }
    banda(SUELO_Y, ALTO_VENTANA, Color{70, 90, 150});                    // lona
    banda(SUELO_Y, SUELO_Y + 5, Color{200, 60, 60});
    gfx_color(Color{55, 72, 125});
    for (int x = 0; x < ANCHO_VENTANA; x += 60) gfx_linea(x, SUELO_Y + 5, x - 40, ALTO_VENTANA);
}

// Bosque de bambú: tres capas de tallos con niebla y vaivén suave
void fondo_bambu(int anim) {
    banda(0, 150, Color{40, 70, 60});
    banda(150, 260, Color{70, 110, 90});
    banda(260, SUELO_Y, Color{110, 150, 110});
    gfx_color(Color{225, 240, 205}); gfx_circ_lleno(640, 80, 38);        // luna entre la niebla
    for (int capa = 0; capa < 3; capa++) {
        int grosor = 8 + capa * 8;
        int paso = 70 - capa * 14;
        Color verde = { 125 - capa * 38, 175 - capa * 36, 125 - capa * 34 };
        Color nudo = { verde.r - 28, verde.g - 28, verde.b - 24 };
        for (int x = -10 + capa * 17; x < ANCHO_VENTANA + 20; x += paso) {
            int vaiven = (int)(3 * sin(anim * 0.03 + x * 0.05 + capa));
            gfx_color(verde);
            gfx_rect_lleno(x + vaiven, 0, x + vaiven + grosor, SUELO_Y);
            gfx_color(nudo);
            for (int y = 30 + (x % 40 + 40) % 40; y < SUELO_Y; y += 60)
                gfx_rect_lleno(x + vaiven - 1, y, x + vaiven + grosor + 1, y + 4);
        }
        gfx_color(Color{150 + capa * 12, 195 + capa * 8, 165});          // niebla entre capas
        for (int x = 0; x < ANCHO_VENTANA; x += 18)
            gfx_linea(x, 300 + capa * 14 + (int)(2 * sin(anim * 0.04 + x * 0.1)), x + 12, 300 + capa * 14);
    }
    banda(SUELO_Y, ALTO_VENTANA, Color{72, 62, 46});
    banda(SUELO_Y, SUELO_Y + 4, Color{115, 100, 72});
    for (unsigned i = 0; i < 40; i++) {                                  // hojas caídas
        int x = hash_num(i + 7) % ANCHO_VENTANA, y = SUELO_Y + 8 + hash_num(i + 99) % 60;
        gfx_color(i % 2 ? Color{110, 140, 70} : Color{150, 150, 80});
        gfx_linea(x, y, x + 10, y - 3);
    }
}

// Frasco Erlenmeyer: cuello, cuerpo triangular y líquido de color
void frasco(int x, int y_base, const Color& liquido) {
    gfx_color(Color{210, 230, 240});
    gfx_rect_lleno(x - 4, y_base - 36, x + 4, y_base - 20);
    for (int k = 0; k <= 20; k++) {
        int w = 4 + (k * 14) / 20;
        gfx_color(k > 8 ? liquido : Color{210, 230, 240});
        gfx_linea(x - w, y_base - 20 + k, x + w, y_base - 20 + k);
    }
    gfx_color(Color{90, 110, 120});
    gfx_linea(x - 4, y_base - 36, x - 4, y_base - 20); gfx_linea(x + 4, y_base - 36, x + 4, y_base - 20);
    gfx_linea(x - 4, y_base - 20, x - 18, y_base); gfx_linea(x + 4, y_base - 20, x + 18, y_base);
    gfx_linea(x - 18, y_base, x + 18, y_base);
}

// Laboratorio de bioquímica: azulejos, ventana, pizarra con fórmulas, estantes y mesón
void fondo_laboratorio(int anim) {
    banda(0, SUELO_Y, Color{214, 224, 228});
    gfx_color(Color{185, 198, 204});
    for (int x = 0; x < ANCHO_VENTANA; x += 50) gfx_linea(x, 0, x, SUELO_Y);
    for (int y = 0; y < SUELO_Y; y += 50) gfx_linea(0, y, ANCHO_VENTANA, y);
    gfx_color(Color{90, 70, 50});   gfx_rect_lleno(50, 28, 250, 160);    // ventana
    gfx_color(Color{150, 200, 235}); gfx_rect_lleno(56, 34, 244, 154);
    gfx_color(Color{90, 70, 50});   gfx_linea(150, 34, 150, 154); gfx_linea(56, 94, 244, 94);
    gfx_color(Color{235, 245, 255}); gfx_circ_lleno(90 + (anim / 4) % 100, 60, 10);   // nube que cruza
    gfx_color(Color{70, 50, 35});   gfx_rect_lleno(330, 28, 610, 150);   // pizarra
    gfx_color(Color{35, 85, 60});   gfx_rect_lleno(336, 34, 604, 144);
    gfx_color(Color{235, 235, 235});
    gfx_texto(348, 50, "GLUCOSA + O2 -> CO2 + H2O");
    gfx_texto(348, 74, "AMINOACIDO = NH2 + COOH");
    gfx_texto(348, 98, "LEY DE BEER:  A = e * b * c");
    gfx_texto(348, 122, "280 nm  /  540 nm (BIURET)");
    gfx_color(Color{120, 90, 60});                                       // estantes con frascos
    gfx_rect_lleno(640, 96, 790, 102); gfx_rect_lleno(640, 176, 790, 182);
    const Color liquidos[4] = { {60, 200, 120}, {230, 90, 90}, {80, 140, 240}, {240, 200, 60} };
    for (int i = 0; i < 4; i++) {
        frasco(665 + i * 38, 96, liquidos[i]);
        frasco(665 + i * 38, 176, liquidos[(i + 2) % 4]);
    }
    gfx_color(Color{70, 78, 90});                                        // mesón del fondo
    gfx_rect_lleno(0, 250, ANCHO_VENTANA, SUELO_Y);
    gfx_color(Color{225, 232, 238}); gfx_rect_lleno(0, 244, ANCHO_VENTANA, 254);
    for (int i = 0; i < 6; i++) frasco(60 + i * 120, 244, liquidos[i % 4]);
    gfx_color(Color{40, 40, 50});                                        // microscopio
    gfx_rect_lleno(420, 214, 432, 244); gfx_rect_lleno(408, 238, 446, 244);
    gfx_linea(426, 214, 446, 196); gfx_circ_lleno(448, 194, 5);
    for (int y = 0; y < 4; y++)                                          // piso de losetas
        for (int x = 0; x < 16; x++) {
            gfx_color(((x + y) % 2) ? Color{150, 158, 168} : Color{175, 182, 192});
            gfx_rect_lleno(x * 50, SUELO_Y + y * 18, x * 50 + 50, SUELO_Y + y * 18 + 18);
        }
    banda(SUELO_Y, SUELO_Y + 3, Color{110, 116, 126});
}

void dibujar_fondo(int id, int anim) {
    if (id == 1)      fondo_noche(anim);
    else if (id == 2) fondo_dojo();
    else if (id == 3) fondo_playa(anim);
    else if (id == 4) fondo_arena(anim);
    else if (id == 5) fondo_bambu(anim);
    else if (id == 6) fondo_laboratorio(anim);
    else              fondo_ciudad();
}

void dibujar_fondo_menu(int anim) {
    banda(0, ALTO_VENTANA, Color{18, 10, 38});
    for (int i = 0; i < 16; i++) {
        int y = (i * 34 + anim) % (ALTO_VENTANA + 34) - 34;
        gfx_color(i % 2 ? Color{38, 18, 72} : Color{28, 14, 58});
        gfx_rect_lleno(0, y, ANCHO_VENTANA, y + 14);
    }
}

// ============================================================================
// 11. TEXTO Y HUD
// ============================================================================
void texto_centrado(int y, const string& s, const Color& c, bool negrita = false) {
    int x = (ANCHO_VENTANA - 8 * (int)s.size()) / 2;
    gfx_color(c);
    gfx_texto(x, y, s);
    if (negrita) gfx_texto(x + 1, y, s);
}

void dibujar_barra_vida(int x, int y, int ancho, int alto, int vida, int vida_max, bool desde_derecha) {
    gfx_color(Color{255, 255, 255});
    gfx_rect_lleno(x - 3, y - 3, x + ancho + 3, y + alto + 3);
    gfx_color(Color{60, 10, 10});
    gfx_rect_lleno(x, y, x + ancho, y + alto);

    float prop = vida / (float)vida_max;
    int w = (int)(ancho * prop);
    if (prop > 0.5f)       gfx_color(Color{40, 200, 60});
    else if (prop > 0.25f) gfx_color(Color{240, 210, 30});
    else                   gfx_color(Color{220, 40, 40});
    if (w > 0) {
        if (desde_derecha) gfx_rect_lleno(x + ancho - w, y, x + ancho, y + alto);
        else               gfx_rect_lleno(x, y, x + w, y + alto);
    }
}

// Contador de combo y nombre del remate bajo la barra de cada jugador
void dibujar_combo(const Personaje& p, bool derecha) {
    char buf[40];
    if (p.combo_hits >= 2 && p.combo_timer > 0) {
        snprintf(buf, sizeof buf, "COMBO x%d", p.combo_hits);
        int x = derecha ? ANCHO_VENTANA - 40 - 8 * (int)strlen(buf) : 40;
        gfx_color(Color{255, 160, 40});
        gfx_texto(x, 72, buf);
        gfx_texto(x + 1, 72, buf);
    }
    if (p.combo_nombre_timer > 0) {
        int x = derecha ? ANCHO_VENTANA - 40 - 8 * (int)p.combo_nombre.size() : 40;
        gfx_color((p.combo_nombre_timer / 4) % 2 ? Color{255, 255, 255} : Color{255, 220, 40});
        gfx_texto(x, 90, p.combo_nombre);
        gfx_texto(x + 1, 90, p.combo_nombre);
    }
}

// Barra de energía: azul mientras se carga; parpadea en dorado cuando alcanza el costo del especial.
// La rayita blanca marca cuánto cuesta el especial.
void dibujar_barra_energia(int x, int y, int ancho, int alto, const Personaje& p, bool desde_derecha) {
    gfx_color(Color{255, 255, 255});
    gfx_rect(x - 1, y - 1, x + ancho + 1, y + alto + 1);
    gfx_color(Color{15, 25, 55});
    gfx_rect_lleno(x, y, x + ancho, y + alto);
    int w = ancho * p.energia / ENERGIA_MAX;
    bool listo = (p.esp != ESP_NINGUNO && p.energia >= p.esp_costo);
    if (listo) gfx_color((p.frame_timer / 5) % 2 ? Color{255, 240, 120} : Color{255, 170, 40});
    else       gfx_color(Color{60, 170, 255});
    if (w > 0) {
        if (desde_derecha) gfx_rect_lleno(x + ancho - w, y, x + ancho, y + alto);
        else               gfx_rect_lleno(x, y, x + w, y + alto);
    }
    if (p.esp != ESP_NINGUNO) {
        int mx = ancho * p.esp_costo / ENERGIA_MAX;
        int marca = desde_derecha ? x + ancho - mx : x + mx;
        gfx_color(Color{255, 255, 255});
        gfx_linea(marca, y - 1, marca, y + alto + 1);
    }
}

// Nombre del especial que flota sobre el personaje unos instantes al usarlo
void dibujar_etiqueta_especial(const Personaje& p) {
    if (p.esp_aviso <= 0 || p.esp == ESP_NINGUNO) return;
    string s = p.esp_nombre + "!";
    int sube = (50 - p.esp_aviso) / 3;
    int x = (int)p.x - 4 * (int)s.size();
    if (x < 4) x = 4;
    if (x + 8 * (int)s.size() > ANCHO_VENTANA - 4) x = ANCHO_VENTANA - 4 - 8 * (int)s.size();
    int y = (int)SUELO_Y - 150 - sube;
    gfx_color(Color{0, 0, 0});
    gfx_texto(x + 1, y + 1, s);
    gfx_color((p.esp_aviso / 4) % 2 ? Color{255, 255, 255} : Color{255, 220, 60});
    gfx_texto(x, y, s);
}

void dibujar_hud(const Personaje& j1, const Personaje& j2, int seg, int ronda,
                 int v1, int v2, const Config& cfg) {
    const int ANCHO_BARRA = 320, ALTO_BARRA = 22, Y_BARRA = 34;
    dibujar_barra_vida(40, Y_BARRA, ANCHO_BARRA, ALTO_BARRA, j1.salud, j1.salud_max, false);
    dibujar_barra_vida(ANCHO_VENTANA - 40 - ANCHO_BARRA, Y_BARRA, ANCHO_BARRA, ALTO_BARRA,
                       j2.salud, j2.salud_max, true);
    dibujar_barra_energia(40, 60, 320, 7, j1, false);
    dibujar_barra_energia(ANCHO_VENTANA - 40 - 320, 60, 320, 7, j2, true);
    gfx_color(Color{255, 255, 255});
    gfx_texto(40, 10, j1.nombre);
    gfx_texto(ANCHO_VENTANA - 40 - 8 * (int)j2.nombre.size(), 10, j2.nombre);

    // Ronda / arcade, cronómetro y rondas ganadas
    char buf[48];
    if (cfg.modo == 2) snprintf(buf, sizeof buf, "ARCADE %d/%d  ROUND %d", cfg.arc_pos + 1, cfg.arc_total, ronda);
    else if (cfg.modo == 3) snprintf(buf, sizeof buf, "MODO PRACTICA");
    else               snprintf(buf, sizeof buf, "ROUND %d", ronda);
    texto_centrado(10, buf, Color{255, 220, 120});
    if (cfg.modo == 3) snprintf(buf, sizeof buf, "--");
    else               snprintf(buf, sizeof buf, "%d", seg);
    texto_grande_centrado(34, buf, 3, seg <= 10 ? Color{255, 70, 60} : Color{255, 255, 255});
    for (int i = 0; cfg.modo != 3 && i < RONDAS_PARA_GANAR; i++) {
        gfx_color(Color{255, 220, 40});
        int xa = ANCHO_VENTANA / 2 - 20 - i * 14, xb = ANCHO_VENTANA / 2 + 20 + i * 14;
        gfx_circ(xa, 66, 5); gfx_circ(xb, 66, 5);
        if (i < v1) gfx_circ_lleno(xa, 66, 4);
        if (i < v2) gfx_circ_lleno(xb, 66, 4);
    }
    dibujar_combo(j1, false);
    dibujar_combo(j2, true);

    // Aviso de furia de Mafe (parpadea)
    const Personaje* js[2] = { &j1, &j2 };
    for (int i = 0; i < 2; i++) {
        if (js[i]->aviso_timer > 0 && js[i]->hab == HAB_FURIA) {
            string s = "!!! " + js[i]->alias + " ESTA ENOJADA !!!";
            texto_centrado(110, s, (js[i]->aviso_timer / 5) % 2 ? Color{255, 60, 40} : Color{255, 255, 255}, true);
        }
    }
}

// ============================================================================
// 12. PANTALLAS: MENÚ, SELECCIÓN DE PERSONAJE, SELECCIÓN DE FONDO
// ============================================================================
bool tecla_izq() {
    bool r = nueva(TK_IZQ) || nueva('A');
    if (r) reproducir(SND_MENU);
    return r;
}
bool tecla_der() {
    bool r = nueva(TK_DER) || nueva('D');
    if (r) reproducir(SND_MENU);
    return r;
}
bool tecla_arriba_abajo() {
    bool r = nueva(TK_ARR) || nueva(TK_ABA) || nueva('W') || nueva('S');
    if (r) reproducir(SND_MENU);
    return r;
}
bool tecla_ok() {
    bool r = nueva(TK_ENTER) || nueva('Z') || nueva('F') || nueva('J');
    if (r) reproducir(SND_OK);
    return r;
}
bool tecla_atras() { return nueva(TK_ESC) || nueva('X') || nueva('K'); }

int n_seleccionables() { return PROFE_SOLO_CPU ? NUM_PERSONAJES - 1 : NUM_PERSONAJES; }
bool cpu_es_profe(const Config& cfg) { return PROFE_SOLO_CPU && cfg.modo == 0; }

Personaje crear_vista(int id, float x, float y, int dir) {
    Personaje p = crear_personaje(x, dir, id, false, "");
    p.y = y;
    return p;
}

// ---------------------------------------------------------------------------
// NOMBRES DE TECLAS (para mostrar los controles configurados)
// ---------------------------------------------------------------------------
const char* NOMBRES_ACCION[8] = { "IZQUIERDA", "DERECHA", "AGACHARSE", "SALTAR", "GOLPE", "PATADA", "ESPECIAL", "AGARRE" };

string nombre_tecla(int vk) {
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) return string(1, (char)vk);
    switch (vk) {
        case 0x25: return "IZQ";   case 0x26: return "ARR";   case 0x27: return "DER";   case 0x28: return "ABA";
        case 0x20: return "ESPACIO"; case 0x09: return "TAB";  case 0x10: return "SHIFT"; case 0x11: return "CTRL";
        case 0x12: return "ALT";   case 0x08: return "BORRAR"; case 0x0D: return "ENTER"; case 0x1B: return "ESC";
        case 0x2D: return "INS";   case 0x2E: return "SUPR";  case 0x24: return "INICIO"; case 0x23: return "FIN";
        case 0x21: return "REPAG"; case 0x22: return "AVPAG";
        case 0xBA: return ";";     case 0xBB: return "+";     case 0xBC: return ",";     case 0xBD: return "-";
        case 0xBE: return ".";     case 0xBF: return "/";     case 0xC0: return "`";     case 0xDB: return "[";
        case 0xDC: return "\\";    case 0xDD: return "]";     case 0xDE: return "'";
        case 0x6A: return "NUM*";  case 0x6B: return "NUM+";  case 0x6D: return "NUM-";  case 0x6E: return "NUM.";
        case 0x6F: return "NUM/";
        default: break;
    }
    if (vk >= 0x60 && vk <= 0x69) return string("NUM") + string(1, (char)('0' + (vk - 0x60)));
    char buf[16];
    snprintf(buf, sizeof buf, "TECLA %d", vk);
    return buf;
}

// Versión corta (máx. 3 letras) para listas de combos
string nombre_corto(int vk) {
    string n = nombre_tecla(vk);
    return n.size() > 3 ? n.substr(0, 3) : n;
}

// Teclas que no se pueden asignar a una acción (las usa el propio juego)
bool tecla_reservada(int vk) {
    return vk < 8 || vk == TK_ESC || vk == TK_ENTER || vk == 'P' || vk == 'M' || vk == 'Q'
        || (vk >= 0x70 && vk <= 0x87) || vk == 0x5B || vk == 0x5C || vk == 0x5D;
}

// ¿La tecla ya está asignada a otra acción? Devuelve de qué jugador (0/1) y qué acción
bool buscar_conflicto(int vk, int& jugador, int& accion) {
    for (int j = 0; j < 2; j++)
        for (int a = 0; a < 8; a++)
            if (campo_ctrl(j == 0 ? CTRL_J1 : CTRL_J2, a) == vk) { jugador = j; accion = a; return true; }
    return false;
}

void restaurar_controles() {
    CTRL_J1 = CTRL_J1_DEF;
    CTRL_J2 = CTRL_J2_DEF;
}

// "P1: IZQ/DER/ABA/ARR + J golpe + K patada + L especial + U agarre"
string resumen_controles(const Controles& c, const string& etiqueta) {
    return etiqueta + ": " + nombre_tecla(c.izq) + "/" + nombre_tecla(c.der) + "/" + nombre_tecla(c.abajo) + "/"
         + nombre_tecla(c.arriba) + " + " + nombre_tecla(c.golpe) + " golpe + " + nombre_tecla(c.patada)
         + " patada + " + nombre_tecla(c.especial) + " especial + " + nombre_tecla(c.agarre) + " agarre";
}

// ---------------------------------------------------------------------------
// ARCADE: preparación, tiempo y récord
// ---------------------------------------------------------------------------
// MODO ARCADE: rivales al azar (sin repetir ni incluirte) y El Profe como jefe final
void preparar_arcade(Config& cfg) {
    int cand[NUM_PERSONAJES];
    int n = 0;
    for (int i = 0; i < NUM_PERSONAJES; i++)
        if (i != ID_PROFE && i != cfg.pj1) cand[n++] = i;
    for (int i = n - 1; i > 0; i--) {                    // mezclar (Fisher-Yates)
        int j = rand() % (i + 1);
        int t = cand[i]; cand[i] = cand[j]; cand[j] = t;
    }
    int m = (n < ARCADE_RIVALES) ? n : ARCADE_RIVALES;
    for (int i = 0; i < m; i++) cfg.arc_orden[i] = cand[i];
    cfg.arc_orden[m] = ID_PROFE;
    cfg.arc_total = m + 1;
    cfg.arc_pos = 0;
    cfg.arc_continues = ARCADE_CONTINUES;
    cfg.arc_frames = 0;
    cfg.arc_seg = 0;
    cfg.arc_record = false;
    cfg.pj2 = cfg.arc_orden[0];
    cfg.fondo = rand() % NUM_FONDOS;
}

string formato_tiempo(int seg) {
    if (seg <= 0) return "--:--";
    char buf[16];
    snprintf(buf, sizeof buf, "%d:%02d", seg / 60, seg % 60);
    return buf;
}

// Al completar el arcade: calcula el tiempo, revisa el récord del personaje y guarda el archivo
void registrar_arcade(Config& cfg) {
    int seg = cfg.arc_frames / FPS_JUEGO;
    if (seg < 1) seg = 1;
    cfg.arc_seg = seg;
    int& mejor = g_mejor_arcade[cfg.pj1];
    cfg.arc_record = (mejor == 0 || seg < mejor);
    if (cfg.arc_record) mejor = seg;
    g_arcade_completados++;
    guardar_datos(cfg);
}

// ---------------------------------------------------------------------------
// MENÚ PRINCIPAL
// ---------------------------------------------------------------------------
Pantalla pantalla_menu(Config& cfg, int anim) {
    static int sel = 0;
    const int N = 8;
    Pantalla sig = PANT_MENU;

    if (nueva(TK_ARR)) { sel = (sel + N - 1) % N; reproducir(SND_MENU); }
    if (nueva(TK_ABA)) { sel = (sel + 1) % N; reproducir(SND_MENU); }
    if (sel == 6) {                                      // dificultad con izquierda/derecha
        if (tecla_izq()) cfg.dificultad = (cfg.dificultad + 2) % 3;
        if (tecla_der()) cfg.dificultad = (cfg.dificultad + 1) % 3;
    }
    if (tecla_ok()) {
        if (sel == 0) { cfg.modo = 0; sig = PANT_SEL_J1; }
        else if (sel == 1) { cfg.modo = 2; sig = PANT_SEL_J1; }
        else if (sel == 2) { cfg.modo = 1; sig = PANT_SEL_J1; }
        else if (sel == 3) { cfg.modo = 3; sig = PANT_SEL_J1; }
        else if (sel == 4) { sig = PANT_CONTROLES; }
        else if (sel == 5) { sig = PANT_AYUDA; }
        else if (sel == 6) { cfg.dificultad = (cfg.dificultad + 1) % 3; }
        else sig = PANT_SALIR;
    }
    if (nueva(TK_ESC)) sig = PANT_SALIR;

    // ---- dibujo ----
    dibujar_fondo_menu(anim);
    gfx_color(Color{200, 30, 40}); gfx_rect_lleno(70, 20, 730, 104);
    gfx_color(Color{255, 210, 40}); gfx_rect(70, 20, 730, 104); gfx_rect(74, 24, 726, 100);
    texto_grande_centrado(34, "STREET FIGHTER", 5, Color{255, 255, 255});
    texto_centrado(78, "- D E M A K E   M I N I W I N -", Color{255, 220, 120});

    Personaje a = crear_vista(0, 120, 350, 1), b = crear_vista(ID_PROFE, 680, 350, -1);
    animar_vista(a, anim, 0); animar_vista(b, anim, 60);
    dibujar_personaje(a, 350); dibujar_personaje(b, 350);

    string items[8];
    items[0] = "1 JUGADOR  (VS CPU)";
    items[1] = "MODO ARCADE";
    items[2] = "2 JUGADORES";
    items[3] = "MODO PRACTICA";
    items[4] = "CONTROLES";
    items[5] = "COMO JUGAR";
    items[6] = string("DIFICULTAD CPU:  < ") + DIFICULTADES[cfg.dificultad].nombre + " >";
    items[7] = "SALIR";
    for (int i = 0; i < N; i++) {
        int y = 112 + i * 26;
        if (i == sel) {
            gfx_color(Color{255, 210, 40});
            gfx_rect_lleno(250, y - 3, 550, y + 19);
            texto_centrado(y + 1, items[i], Color{20, 10, 40}, true);
        } else {
            texto_centrado(y + 1, items[i], Color{230, 230, 255});
        }
    }
    if (PROFE_SOLO_CPU) texto_centrado(322, "EN 1 JUGADOR TU RIVAL ES EL PROFE", Color{255, 150, 150});
    if (g_arcade_completados > 0) {
        char buf[48];
        snprintf(buf, sizeof buf, "ARCADES COMPLETADOS: %d", g_arcade_completados);
        texto_centrado(342, buf, Color{200, 200, 255});
    }
    texto_centrado(ALTO_VENTANA - 30, "ARRIBA/ABAJO: mover    ENTER: elegir    IZQ/DER: dificultad", Color{170, 170, 210});
    return sig;
}

// ---------------------------------------------------------------------------
// PANTALLA DE CONTROLES (redefinir teclas, mando)
// ---------------------------------------------------------------------------
Pantalla pantalla_controles(Config& cfg, int anim) {
    static int jug = 0, fila = 0;
    static bool capturando = false;
    static string aviso = "";
    const int FILAS = 11;                                // 8 acciones + mando + restaurar + volver
    Pantalla sig = PANT_CONTROLES;

    if (capturando) {
        // Esperando la nueva tecla. ESC cancela. Se rechazan las reservadas y las repetidas.
        if (nueva(TK_ESC)) { capturando = false; aviso = "CANCELADO"; }
        else for (int vk = 8; vk < 255; vk++) {
            if (!nueva(vk)) continue;
            if (tecla_reservada(vk)) { aviso = "ESA TECLA ESTA RESERVADA: " + nombre_tecla(vk); break; }
            int cj = 0, ca = 0;
            if (buscar_conflicto(vk, cj, ca) && !(cj == jug && ca == fila)) {
                aviso = string("YA LA USA J") + (cj == 0 ? "1" : "2") + " PARA " + NOMBRES_ACCION[ca];
                break;
            }
            campo_ctrl(jug == 0 ? CTRL_J1 : CTRL_J2, fila) = vk;
            capturando = false;
            aviso = "ASIGNADA: " + nombre_tecla(vk);
            reproducir(SND_OK);
            break;
        }
    } else {
        if (nueva(TK_ARR) || nueva('W')) { fila = (fila + FILAS - 1) % FILAS; reproducir(SND_MENU); aviso = ""; }
        if (nueva(TK_ABA) || nueva('S')) { fila = (fila + 1) % FILAS; reproducir(SND_MENU); aviso = ""; }
        if (fila < 8 && (tecla_izq() || tecla_der())) jug = 1 - jug;
        if (tecla_ok()) {
            if (fila < 8) { capturando = true; aviso = "PRESIONA LA NUEVA TECLA (ESC CANCELA)"; }
            else if (fila == 8) { g_mando_activo = !g_mando_activo; }
            else if (fila == 9) { restaurar_controles(); aviso = "CONTROLES RESTAURADOS"; }
            else sig = PANT_MENU;
        }
        if (tecla_atras()) sig = PANT_MENU;
    }
    g_bloquear_mando = capturando;                       // mientras se captura, el mando no escribe teclas
    if (sig != PANT_CONTROLES) { guardar_datos(cfg); aviso = ""; }

    // ---- dibujo ----
    dibujar_fondo_menu(anim);
    texto_grande_centrado(14, "CONTROLES", 4, Color{255, 220, 60});
    for (int j = 0; j < 2; j++) {
        int x0 = (j == 0) ? 40 : 420, x1 = x0 + 340;
        Controles& c = (j == 0) ? CTRL_J1 : CTRL_J2;
        gfx_color(j == jug ? Color{255, 220, 60} : Color{190, 190, 230});
        gfx_texto(x0, 62, j == 0 ? "JUGADOR 1" : "JUGADOR 2");
        for (int i = 0; i < 8; i++) {
            int y = 86 + i * 26;
            bool sel = (fila < 8 && j == jug && i == fila);
            if (sel) { gfx_color(Color{255, 210, 40}); gfx_rect_lleno(x0 - 6, y - 4, x1, y + 19); }
            gfx_color(sel ? Color{20, 10, 40} : Color{235, 235, 255});
            gfx_texto(x0, y, NOMBRES_ACCION[i]);
            string t = (sel && capturando) ? (((anim / 8) % 2) ? "..." : " ") : nombre_tecla(campo_ctrl(c, i));
            gfx_texto(x1 - 8 * (int)t.size() - 6, y, t);
        }
    }
    string extra[3];
    extra[0] = string("MANDO (GAMEPAD): ") + (g_mando_activo ? "ACTIVADO" : "DESACTIVADO");
    extra[1] = "RESTAURAR TECLAS";
    extra[2] = "VOLVER";
    for (int k = 0; k < 3; k++) {
        int y = 304 + k * 26;
        if (fila == 8 + k) {
            gfx_color(Color{255, 210, 40});
            gfx_rect_lleno(250, y - 3, 550, y + 19);
            texto_centrado(y + 1, extra[k], Color{20, 10, 40}, true);
        } else {
            texto_centrado(y + 1, extra[k], Color{230, 230, 255});
        }
    }
    string estado = string("MANDO 1: ") + (g_mando_conectado[0] ? "CONECTADO" : "NO DETECTADO")
                  + "     MANDO 2: " + (g_mando_conectado[1] ? "CONECTADO" : "NO DETECTADO");
    texto_centrado(384, estado, Color{170, 200, 255});
    if (!aviso.empty()) texto_centrado(402, aviso, Color{255, 220, 120}, true);
    texto_centrado(ALTO_VENTANA - 22, "ARRIBA/ABAJO: fila   IZQ/DER: jugador   ENTER: cambiar   ESC: volver", Color{170, 170, 210});
    return sig;
}

// ---------------------------------------------------------------------------
// PANTALLA "COMO JUGAR" (4 páginas; las teclas se leen de los controles configurados)
// ---------------------------------------------------------------------------
const char* DESCRIPCION_ESP[ESP_TOTAL] = {
    "",
    "Golpe ascendente que lanza al rival por el aire. Ideal contra saltos.",
    "Giro que golpea a ambos lados. Sirve cuando te rodean.",
    "Onda por el piso. Se bloquea agachado o se esquiva saltando.",
    "Carga con armadura: aguanta golpes mientras avanza.",
    "Lanza tarjetas a la altura del pecho. Se esquivan agachado.",
    "Salto con patada. Muy fuerte, pero queda vulnerable al caer.",
    "Embestida muy rapida y larga para sorprender de lejos.",
    "Te enfurece al instante: mas fuerza y velocidad.",
    "Te cura vida durante unos segundos. Solo sirve si estas herido."
};

// Una fila de ayuda: la tecla en amarillo y su descripción en blanco
void fila_ayuda(int x, int y, const string& tecla, const string& desc, int sangria = 100) {
    gfx_color(Color{255, 220, 60});
    gfx_texto(x, y, tecla);
    gfx_color(Color{235, 235, 255});
    gfx_texto(x + sangria, y, desc);
}

Pantalla pantalla_ayuda(int anim) {
    static int pagina = 0;
    const int PAGINAS = 4;
    Pantalla sig = PANT_AYUDA;
    if (tecla_izq()) pagina = (pagina + PAGINAS - 1) % PAGINAS;
    if (tecla_der()) pagina = (pagina + 1) % PAGINAS;
    if (tecla_ok() ) pagina = (pagina + 1) % PAGINAS;
    if (tecla_atras()) { sig = PANT_MENU; pagina = 0; }

    dibujar_fondo_menu(anim);
    const char* titulos[4] = { "CONTROLES", "MOVIMIENTOS", "COMBOS Y BLOQUEO", "ENERGIA Y ESPECIALES" };
    texto_grande_centrado(14, titulos[pagina], 4, Color{255, 220, 60});

    if (pagina == 0) {
        gfx_color(Color{255, 150, 150}); gfx_texto(50, 62, "JUGADOR 1");
        gfx_texto(430, 62, "JUGADOR 2");
        for (int j = 0; j < 2; j++) {
            const Controles& c = (j == 0) ? CTRL_J1 : CTRL_J2;
            int x = (j == 0) ? 50 : 430;
            string mover = nombre_tecla(c.izq) + "/" + nombre_tecla(c.der) + "/" + nombre_tecla(c.abajo) + "/" + nombre_tecla(c.arriba);
            fila_ayuda(x, 86,  mover,                    "mover, agacharse, saltar", 130);
            fila_ayuda(x, 106, nombre_tecla(c.golpe),    "golpe", 130);
            fila_ayuda(x, 126, nombre_tecla(c.patada),   "patada", 130);
            fila_ayuda(x, 146, nombre_tecla(c.especial), "especial (gasta energia)", 130);
            fila_ayuda(x, 166, nombre_tecla(c.agarre),   "agarre", 130);
            fila_ayuda(x, 186, "ATRAS",                  j == 0 ? "mantener para bloquear" : "la contraria a donde miras", 130);
        }
        gfx_color(Color{255, 150, 150}); gfx_texto(50, 222, "GENERAL");
        fila_ayuda(50, 242, "P / ESC",  "pausa (en pausa: ESC otra vez sale al menu)");
        fila_ayuda(50, 260, "M",        "sonido ON / OFF");
        fila_ayuda(50, 278, "F1 / F2",  "ver las cajas de golpe / ver los FPS");
        fila_ayuda(50, 296, "F3 / F4",  "solo en PRACTICA: cambiar el muneco / reiniciar");
        fila_ayuda(50, 314, "R",        "elegir al azar en los menus de seleccion");
        gfx_color(Color{190, 190, 230});
        gfx_texto(50, 346, "Cambia las teclas en el menu CONTROLES (se guardan solas).");
        gfx_texto(50, 364, "MANDO: cruceta o palanca mueve, X golpe, A patada, Y especial, B agarre, START pausa.");
        gfx_texto(50, 382, "El juego solo recibe teclas cuando su ventana esta al frente.");
    } else if (pagina == 1) {
        fila_ayuda(40, 66,  "AGACHADO + GOLPE",   "golpe rapido de poco dano", 190);
        fila_ayuda(40, 90,  "AGACHADO + PATADA",  "BARRIDO: golpea el piso y derriba. Se esquiva saltando.", 190);
        fila_ayuda(40, 114, "SALTO + GOLPE/PATADA", "ataque aereo, uno por salto. Es un ataque alto.", 190);
        fila_ayuda(40, 138, "AGARRE",             "corto alcance: ignora la guardia y lanza al rival.", 190);
        fila_ayuda(40, 162, "2 TOQUES ATRAS",     "paso rapido hacia atras (esquiva los primeros instantes).", 190);
        gfx_color(Color{235, 235, 255});
        gfx_texto(40, 192, "El agarre solo funciona en el piso, contra alguien libre (no en el aire ni aturdido).");
        gfx_texto(40, 210, "Quien cae por un uppercut, barrido o agarre se levanta invulnerable un momento.");
        gfx_color(Color{255, 150, 150}); gfx_texto(40, 246, "PIEDRA, PAPEL O TIJERA");
        fila_ayuda(40, 268, "ATAQUE",  "le gana al AGARRE (el agarre es lento).", 110);
        fila_ayuda(40, 286, "AGARRE",  "le gana a la GUARDIA.", 110);
        fila_ayuda(40, 304, "GUARDIA", "le gana al ATAQUE (con la guardia correcta).", 110);
        gfx_color(Color{190, 190, 230});
        gfx_texto(40, 340, "Los ataques aereos son altos: la guardia agachada NO los frena.");
        gfx_texto(40, 358, "Los combos largos hacen menos dano en cada golpe (tope: 45% de la vida).");
    } else if (pagina == 2) {
        string g = nombre_corto(CTRL_J1.golpe), k = nombre_corto(CTRL_J1.patada);
        gfx_color(Color{235, 235, 255});
        gfx_texto(40, 62, "Si tu golpe o patada CONECTA, presiona otro ataque antes de que termine");
        gfx_texto(40, 80, "para encadenarlo (hasta 3). El tercero es un REMATE con mas dano y empuje.");
        for (int i = 0; i < 8; i++) {
            string sec;
            for (int paso = 0; paso < 3; paso++) {              // bit alto = primer golpe (0 = golpe, 1 = patada)
                int bit = (i >> (2 - paso)) & 1;
                if (paso > 0) sec += " ";
                sec += bit ? k : g;
            }
            int x = (i < 4) ? 60 : 430;
            int y = 112 + (i % 4) * 20;
            fila_ayuda(x, y, sec, NOMBRES_COMBO[i], 90);
        }
        gfx_color(Color{255, 150, 150}); gfx_texto(40, 212, "BLOQUEO (mantener ATRAS)");
        fila_ayuda(40, 236, "DE PIE",    "frena golpes, tarjetas, patada diagonal, ataques aereos", 80);
        fila_ayuda(40, 256, "AGACHADO",  "frena la patada baja, el barrido y la onda sismica", 80);
        gfx_color(Color{235, 235, 255});
        gfx_texto(40, 284, "La patada baja rompe la guardia de pie; la patada diagonal rompe la de agachado.");
        gfx_texto(40, 302, "Bloquear deja el 20% del dano, nunca te mata y da algo de energia.");
        gfx_color(Color{190, 190, 230});
        gfx_texto(40, 336, "TRUCO: si un ataque conecta, tambien puedes cancelarlo en tu ESPECIAL");
        gfx_texto(40, 354, string("(tecla ") + nombre_tecla(CTRL_J1.especial) + " / " + nombre_tecla(CTRL_J2.especial) + ") si tienes energia suficiente.");
    } else {
        gfx_color(Color{235, 235, 255});
        gfx_texto(30, 56, "La barra de ENERGIA (bajo la vida) se llena al golpear (+10), recibir golpes (+8)");
        gfx_texto(30, 72, "y bloquear (+3/+4). La rayita blanca marca el costo del especial: parpadea al estar listo.");
        for (int i = 0; i < NUM_PERSONAJES; i++) {
            const DatosPersonaje& d = PERSONAJES[i];
            int y = 96 + i * 36;
            char buf[96];
            snprintf(buf, sizeof buf, "%s - %s (%d)", d.nombre, d.esp_nombre, d.esp_costo);
            gfx_color(Color{255, 220, 60});
            gfx_texto(30, y, buf);
            gfx_color(Color{210, 210, 240});
            gfx_texto(60, y + 16, DESCRIPCION_ESP[d.esp]);
        }
    }

    char buf[80];
    snprintf(buf, sizeof buf, "Pagina %d/%d     IZQ/DER: cambiar     ESC: volver", pagina + 1, PAGINAS);
    texto_centrado(ALTO_VENTANA - 30, buf, Color{170, 170, 210});
    return sig;
}

// ---------------------------------------------------------------------------
// SELECCIÓN DE PERSONAJE Y DE ESCENARIO
// ---------------------------------------------------------------------------
Pantalla pantalla_seleccion(Config& cfg, int jugador, int anim) {
    int n = n_seleccionables();
    int cols = (n + 1) / 2;
    int& cur = (jugador == 1) ? cfg.pj1 : cfg.pj2;
    if (cur >= n && !(jugador == 2 && cfg.modo == 0)) cur = 0;
    Pantalla sig = (jugador == 1) ? PANT_SEL_J1 : PANT_SEL_J2;

    if (tecla_izq()) cur = (cur + n - 1) % n;
    if (tecla_der()) cur = (cur + 1) % n;
    if (tecla_arriba_abajo()) {                          // saltar entre las dos filas
        if (cur < cols && cur + cols < n) cur += cols;
        else if (cur >= cols) cur -= cols;
    }
    if (nueva('R')) cur = rand() % n;
    if (tecla_ok()) {
        if (jugador == 1) {
            if (cfg.modo == 2) { preparar_arcade(cfg); sig = PANT_VERSUS; }
            else if (cpu_es_profe(cfg)) { cfg.pj2 = ID_PROFE; sig = PANT_SEL_FONDO; }
            else sig = PANT_SEL_J2;
        } else sig = PANT_SEL_FONDO;
    }
    if (tecla_atras()) sig = (jugador == 1) ? PANT_MENU : PANT_SEL_J1;

    dibujar_fondo_menu(anim);
    string titulo = "JUGADOR 1: ELIGE TU LUCHADOR";
    if (cfg.modo == 2) titulo = "MODO ARCADE: ELIGE TU LUCHADOR";
    if (cfg.modo == 3) titulo = "MODO PRACTICA: ELIGE TU LUCHADOR";
    if (jugador == 2) {
        if (cfg.modo == 1)      titulo = "JUGADOR 2: ELIGE TU LUCHADOR";
        else if (cfg.modo == 3) titulo = "ELIGE AL MUNECO DE PRACTICA";
        else                    titulo = "ELIGE AL LUCHADOR DE LA CPU";
    }
    texto_centrado(14, titulo, Color{255, 220, 60}, true);
    if (jugador == 1 && cfg.modo == 2) {
        string niv = string("EL ULTIMO COMBATE ES CONTRA EL PROFE   DIFICULTAD: ") + DIFICULTADES[cfg.dificultad].nombre
                   + "   RECORD: " + formato_tiempo(g_mejor_arcade[cur]);
        texto_centrado(36, niv, Color{255, 150, 150});
    } else if (jugador == 1 && cpu_es_profe(cfg)) {
        string niv = string("RIVAL: EL PROFE (CPU)   DIFICULTAD: ") + DIFICULTADES[cfg.dificultad].nombre;
        texto_centrado(36, niv, Color{255, 150, 150});
    } else if (cfg.modo == 0) {
        string niv = string("DIFICULTAD: ") + DIFICULTADES[cfg.dificultad].nombre;
        texto_centrado(36, niv, Color{200, 200, 255});
    }

    const int GAP = 10;
    int cw = (ANCHO_VENTANA - 40 - (cols - 1) * GAP) / cols;
    const int CH = 172;
    for (int i = 0; i < n; i++) {
        int fila = (i < cols) ? 0 : 1;
        int col = i % cols;
        int x0 = 20 + col * (cw + GAP), x1 = x0 + cw;
        int y0 = 58 + fila * (CH + 8), y1 = y0 + CH;
        bool sel = (i == cur);
        Color marco = (jugador == 1) ? Color{255, 220, 40} : Color{255, 80, 80};
        gfx_color(sel ? Color{75, 48, 120} : Color{34, 22, 58});
        gfx_rect_lleno(x0, y0, x1, y1);
        gfx_color(sel ? marco : Color{90, 70, 130});
        gfx_rect(x0, y0, x1, y1);
        if (sel) { gfx_rect(x0 + 1, y0 + 1, x1 - 1, y1 - 1); gfx_rect(x0 + 2, y0 + 2, x1 - 2, y1 - 2); }

        const DatosPersonaje& d = PERSONAJES[i];
        bool espejo = (jugador == 2 && i == cfg.pj1);
        Personaje v = crear_personaje((float)(x0 + cw / 2), 1, i, espejo, "");
        int pie = y0 + 112;
        v.y = (float)pie;
        if (sel) animar_vista(v, anim, 0); else { v.estado = IDLE; v.frame_timer = anim; }
        dibujar_personaje(v, pie, false, 0.62f);

        gfx_color(Color{255, 255, 255});
        gfx_texto(x0 + cw / 2 - 4 * (int)string(d.nombre).size(), y0 + 5, d.nombre);
        gfx_color(Color{190, 190, 230});
        gfx_texto(x0 + cw / 2 - 4 * (int)string(d.rol).size(), y0 + 20, d.rol);
        char buf[64];
        gfx_color(Color{230, 230, 255});
        snprintf(buf, sizeof buf, "VIDA %d", d.vida);
        gfx_texto(x0 + 10, y0 + 122, buf);
        snprintf(buf, sizeof buf, "VEL x%.2f  FUE x%.2f", d.vel, d.fuerza);
        gfx_texto(x0 + 10, y0 + 140, buf);
        gfx_color(Color{120, 220, 255});                       // especial del personaje
        gfx_texto(x0 + cw / 2 - 4 * (int)string(d.esp_nombre).size(), y0 + 156, d.esp_nombre);

        if (jugador == 2 && i == cfg.pj1) { gfx_color(Color{255, 220, 40}); gfx_texto(x0 + 8, y0 + 5, "P1"); }
        if (sel) {
            gfx_color(marco);
            gfx_texto(x1 - 30, y0 + 5, jugador == 1 ? "P1" : (cfg.modo == 1 ? "P2" : (cfg.modo == 3 ? "DUM" : "CPU")));
        }
    }
    texto_centrado(ALTO_VENTANA - 24, "FLECHAS: mover    ENTER: elegir    R: aleatorio    ESC: volver", Color{170, 170, 210});
    return sig;
}

Pantalla pantalla_fondo(Config& cfg, int anim) {
    Pantalla sig = PANT_SEL_FONDO;
    if (tecla_izq()) cfg.fondo = (cfg.fondo + NUM_FONDOS - 1) % NUM_FONDOS;
    if (tecla_der()) cfg.fondo = (cfg.fondo + 1) % NUM_FONDOS;
    if (nueva('R')) cfg.fondo = rand() % NUM_FONDOS;
    if (tecla_ok()) sig = PANT_COMBATE;
    if (tecla_atras()) sig = cpu_es_profe(cfg) ? PANT_SEL_J1 : PANT_SEL_J2;

    dibujar_fondo(cfg.fondo, anim);
    Personaje a = crear_personaje(200, 1, cfg.pj1, false, "");
    Personaje b = crear_personaje(600, -1, cfg.pj2, cfg.pj1 == cfg.pj2, "");
    a.frame_timer = anim; b.frame_timer = anim;
    dibujar_personaje(a); dibujar_personaje(b);

    gfx_color(Color{0, 0, 0}); gfx_rect_lleno(0, 0, ANCHO_VENTANA, 82);
    gfx_color(Color{255, 210, 40}); gfx_rect(0, 0, ANCHO_VENTANA - 1, 82);
    texto_centrado(10, "ELIGE EL ESCENARIO", Color{255, 220, 60}, true);
    char buf[64];
    snprintf(buf, sizeof buf, "<   %s   >   (%d/%d)", NOMBRES_FONDOS[cfg.fondo], cfg.fondo + 1, NUM_FONDOS);
    texto_centrado(36, buf, Color{255, 255, 255}, true);
    texto_centrado(60, "IZQ/DER: cambiar    ENTER: pelear    R: aleatorio    ESC: volver", Color{170, 170, 210});
    return sig;
}

// Pantalla "VS" entre combates del modo arcade (cada luchador dice su frase de entrada)
int g_versus_timer = 0;

Pantalla pantalla_versus(Config& cfg, int anim) {
    g_versus_timer++;
    Pantalla sig = PANT_VERSUS;
    if (tecla_ok() || g_versus_timer > 170) sig = PANT_COMBATE;
    if (tecla_atras()) sig = PANT_MENU;

    dibujar_fondo(cfg.fondo, anim);
    Personaje a = crear_personaje(200, 1, cfg.pj1, false, "");
    Personaje b = crear_personaje(600, -1, cfg.pj2, cfg.pj1 == cfg.pj2, "");
    animar_vista(a, anim, 0);
    animar_vista(b, anim, 60);
    dibujar_personaje(a); dibujar_personaje(b);
    if (g_versus_timer > 25) {                              // las frases aparecen un instante después
        dibujar_burbuja((int)a.x, 205, a.frase_entrada);
        if (g_versus_timer > 55) dibujar_burbuja((int)b.x, 205, b.frase_entrada);
    }

    gfx_color(Color{0, 0, 0}); gfx_rect_lleno(0, 0, ANCHO_VENTANA, 96);
    gfx_color(Color{255, 210, 40}); gfx_rect(0, 0, ANCHO_VENTANA - 1, 96);
    string titulo = (cfg.arc_pos == cfg.arc_total - 1) ? "COMBATE FINAL" : "";
    if (titulo.empty()) {
        char buf[32];
        snprintf(buf, sizeof buf, "COMBATE %d/%d", cfg.arc_pos + 1, cfg.arc_total);
        titulo = buf;
    }
    texto_grande_centrado(10, titulo, 4, (cfg.arc_pos == cfg.arc_total - 1) ? Color{255, 80, 70} : Color{255, 220, 60});
    string n1 = PERSONAJES[cfg.pj1].nombre, n2 = PERSONAJES[cfg.pj2].nombre;
    texto_grande(30, 62, n1, 3, Color{255, 255, 255});
    texto_grande(ANCHO_VENTANA - 30 - ancho_grande(n2, 3), 62, n2, 3, Color{255, 255, 255});
    texto_grande_centrado(112, "VS", 9, (anim / 6) % 2 ? Color{255, 80, 70} : Color{255, 220, 60});
    texto_centrado(ALTO_VENTANA - 24, "ENTER: empezar    ESC: salir al menu", Color{170, 170, 210});
    return sig;
}

// Final del modo arcade: pose de victoria, epílogo del personaje, tu tiempo y el récord
Pantalla pantalla_arcade_fin(Config& cfg, int anim) {
    Pantalla sig = PANT_ARCADE_FIN;
    if (tecla_ok() || tecla_atras()) sig = PANT_MENU;

    dibujar_fondo_menu(anim);
    texto_grande_centrado(12, "ARCADE", 7, Color{255, 220, 60});
    texto_grande_centrado(70, "COMPLETADO!", 5, Color{255, 255, 255});
    texto_centrado(120, string("FELICIDADES, ") + PERSONAJES[cfg.pj1].nombre + "!", Color{255, 220, 120}, true);
    for (int i = 0; i < 3; i++)
        texto_centrado(148 + i * 20, FINALES_ARCADE[cfg.pj1][i], Color{235, 235, 255});
    string tiempo = string("TU TIEMPO: ") + formato_tiempo(cfg.arc_seg) + "     MEJOR: " + formato_tiempo(g_mejor_arcade[cfg.pj1]);
    texto_centrado(216, tiempo, Color{200, 230, 255}, true);
    if (cfg.arc_record) texto_centrado(236, "NUEVO RECORD!", (anim / 6) % 2 ? Color{255, 220, 60} : Color{255, 120, 90}, true);
    Personaje a = crear_vista(cfg.pj1, 400, 410, 1);
    a.estado = VICTORIA;
    a.frame_timer = anim;
    dibujar_personaje(a, 410);
    texto_centrado(ALTO_VENTANA - 20, "ENTER: volver al menu", Color{170, 170, 210});
    return sig;
}

// ============================================================================
// 13. COMBATE (rondas, cronómetro, K.O., pausa, práctica y fin del combate)
// ============================================================================
enum FaseCombate { FASE_INTRO, FASE_PELEA, FASE_KO, FASE_FIN };

struct Combate {
    Personaje j1, j2;
    Entrada e1, e2;
    CerebroIA cerebro;
    Tarjeta tarjetas[MAX_TARJETAS];
    FaseCombate fase;
    int fase_timer;                    // frames en la fase actual
    int ronda, victorias1, victorias2;
    int tiempo_frames;                 // tiempo restante de la ronda (en frames de lógica)
    bool pausa;
    string banner;                     // texto grande tras la ronda ("K.O.", "TIME OVER"...)
    string mensaje, ganador;           // resultado del combate completo
    const char* frase;                 // frase de victoria del ganador
    bool gano_j1;
    // --- modo práctica ---
    int muneco_modo, muneco_timer;     // comportamiento del muñeco y su reloj interno
    int dano_combo, golpes_combo, sin_dano;     // combo en curso
    int dano_ult, golpes_ult;                   // último combo terminado
};

bool g_debug = false;

// Prepara una ronda nueva: vida completa, posiciones iniciales y cartel "ROUND n"
void iniciar_ronda(Combate& c, const Config& cfg) {
    bool espejo = (cfg.pj1 == cfg.pj2);
    c.j1 = crear_personaje(200, 1,  cfg.pj1, false,  "P1: ");
    c.j2 = crear_personaje(600, -1, cfg.pj2, espejo, (cfg.modo == 1) ? "P2: " : (cfg.modo == 3 ? "MUNECO: " : "CPU: "));
    Entrada vacia = { false, false, false, 0, 0, 0, 0, 0, false, 0, false };
    c.e1 = vacia; c.e2 = vacia;
    c.cerebro.plan = PLAN_NINGUNO;
    c.cerebro.plan_frames = 0;
    c.cerebro.bloq_bajo = false;
    for (int i = 0; i < MAX_TARJETAS; i++) c.tarjetas[i].activa = false;
    limpiar_efectos();
    c.fase = FASE_INTRO;
    c.fase_timer = 0;
    c.banner = "";
    c.tiempo_frames = TIEMPO_RONDA_SEG * FPS_JUEGO;
    reproducir(SND_ROUND);
}

void iniciar_combate(Combate& c, const Config& cfg) {
    c.ronda = 1;
    c.victorias1 = 0;
    c.victorias2 = 0;
    c.pausa = false;
    int niv = cfg.dificultad;                      // en arcade la CPU mejora a medida que avanzas
    if (cfg.modo == 2) niv += cfg.arc_pos / 2;
    if (niv > 2) niv = 2;
    c.cerebro.nivel = niv;
    c.mensaje = ""; c.ganador = ""; c.gano_j1 = false; c.frase = "";
    c.muneco_modo = 0; c.muneco_timer = 0;
    c.dano_combo = c.golpes_combo = c.sin_dano = 0;
    c.dano_ult = c.golpes_ult = 0;
    iniciar_ronda(c, cfg);
    if (cfg.modo == 3) {                           // la práctica empieza directo, sin cartel ni cronómetro
        c.fase = FASE_PELEA;
        c.fase_timer = 100;
        c.tiempo_frames = 1000000;
        g_debug = true;                            // con las cajas de golpe visibles
    }
}

// MUÑECO DE PRACTICA: 0 quieto, 1 guardia de pie, 2 guardia agachado, 3 salta, 4 ataca (como la CPU)
const char* NOMBRES_MUNECO[5] = { "QUIETO", "GUARDIA DE PIE", "GUARDIA AGACHADO", "SALTA", "ATACA (CPU)" };

void controlar_muneco(Personaje& m, const Personaje& rival, int modo, int& timer,
                      CerebroIA& cerebro, const Tarjeta* tarjetas) {
    timer++;
    if (modo == 4) { controlar_ia(m, rival, cerebro, tarjetas, 1); return; }
    m.guardia = (modo == 1 || modo == 2);
    if (!puede_actuar(m)) return;
    m.vx = 0;
    if (modo == 2) cambiar_estado(m, DUCKING);
    else if (modo == 3 && timer % 80 == 0) iniciar_salto(m);
    else if (m.estado != IDLE) cambiar_estado(m, IDLE);
}

void dibujar_panel_practica(const Combate& c) {
    gfx_color(Color{255, 220, 120});
    string s = string("PRACTICA - MUNECO: ") + NOMBRES_MUNECO[c.muneco_modo] + "   (F3 cambia, F4 reinicia)";
    gfx_texto(10, 106, s);
    char buf[110];
    snprintf(buf, sizeof buf, "ULTIMO COMBO: %d golpes, %d de dano   (tope por combo: %d%% de la vida)",
             c.golpes_ult, c.dano_ult, COMBO_TOPE_PORC);
    gfx_color(Color{235, 235, 255});
    gfx_texto(10, 124, buf);
    gfx_texto(10, 142, "Energia infinita y nadie muere. F1 muestra u oculta las cajas de golpe.");
}

// El ganador de la ronda celebra con su pose de victoria
void dar_victoria(Personaje& p) {
    p.estado = VICTORIA;
    p.frame_timer = 0;
    p.vx = 0;
}

// Fin de la ronda: K.O. de alguien, o se acabó el tiempo (gana quien tenga más % de vida)
void terminar_ronda(Combate& c) {
    bool k1 = c.j1.salud <= 0, k2 = c.j2.salud <= 0;
    if (k1 && k2)      { c.victorias1++; c.victorias2++; c.banner = "DOUBLE K.O."; }
    else if (k2)       { c.victorias1++; c.banner = "K.O."; dar_victoria(c.j1); }
    else if (k1)       { c.victorias2++; c.banner = "K.O."; dar_victoria(c.j2); }
    else {
        float p1 = c.j1.salud / (float)c.j1.salud_max;
        float p2 = c.j2.salud / (float)c.j2.salud_max;
        c.banner = "TIME OVER";
        if (p1 > p2)      { c.victorias1++; dar_victoria(c.j1); }
        else if (p2 > p1) { c.victorias2++; dar_victoria(c.j2); }
        else c.banner = "DRAW";
    }
    c.fase = FASE_KO;
    c.fase_timer = 0;
}

// Tras el K.O.: siguiente ronda o fin del combate
void pasar_a_siguiente(Combate& c, const Config& cfg) {
    bool fin = (c.victorias1 >= RONDAS_PARA_GANAR || c.victorias2 >= RONDAS_PARA_GANAR);
    if (!fin) {
        c.ronda++;
        iniciar_ronda(c, cfg);
        return;
    }
    c.fase = FASE_FIN;
    c.fase_timer = 0;
    string etiqueta2 = (cfg.modo == 1) ? "PLAYER 2" : "CPU";
    if (c.victorias1 == c.victorias2) {
        c.mensaje = "DRAW"; c.ganador = ""; c.gano_j1 = false; c.frase = "";
        reproducir(SND_DERROTA);
    } else if (c.victorias1 > c.victorias2) {
        c.mensaje = "PLAYER 1 WINS"; c.ganador = c.j1.alias; c.gano_j1 = true; c.frase = c.j1.frase_victoria;
        reproducir(SND_VICTORIA);
    } else {
        c.mensaje = etiqueta2 + " WINS"; c.ganador = c.j2.alias; c.gano_j1 = false; c.frase = c.j2.frase_victoria;
        reproducir(cfg.modo == 1 ? SND_VICTORIA : SND_DERROTA);
    }
}

Pantalla frame_combate(Combate& c, Config& cfg, int anim) {
    Pantalla sig = PANT_COMBATE;
    if (nueva(TK_F1)) g_debug = !g_debug;
    if (cfg.modo == 3 && !c.pausa) {                       // controles propios de la práctica
        if (nueva(TK_F3)) { c.muneco_modo = (c.muneco_modo + 1) % 5; reproducir(SND_MENU); }
        if (nueva(TK_F4)) { int m = c.muneco_modo; iniciar_combate(c, cfg); c.muneco_modo = m; }
    }

    // PAUSA: P o ESC pausan; si la ventana pierde el foco, se pausa sola.
    // En pausa: P / ENTER continúan y ESC (o Q) sale al menú.
    if (c.fase == FASE_FIN) {
        if (nueva(TK_ESC)) return PANT_MENU;
    } else if (!c.pausa) {
        if (nueva('P') || nueva(TK_ESC) || !g_foco) { c.pausa = true; reproducir(SND_MENU); }
    } else {
        if (g_foco && (nueva('P') || nueva(TK_ENTER))) { c.pausa = false; reproducir(SND_OK); }
        if (nueva(TK_ESC) || nueva('Q')) return PANT_MENU;
    }

    // HITSTOP: al conectar un golpe la acción se congela unos frames
    bool simular = !c.pausa;
    if (simular && g_hitstop > 0) { g_hitstop--; simular = false; }

    if (simular) {
        c.fase_timer++;
        if (g_temblor > 0) g_temblor--;
        actualizar_chispas();

        if (c.fase == FASE_INTRO) {
            actualizar_personaje(c.j1);
            actualizar_personaje(c.j2);
            if (c.fase_timer >= 70) { c.fase = FASE_PELEA; c.fase_timer = 0; reproducir(SND_FIGHT); }

        } else if (c.fase == FASE_PELEA) {
            int salud_antes = c.j2.salud;
            if (cfg.modo == 2) cfg.arc_frames++;                 // el arcade mide el tiempo real de pelea

            // 1) Entrada y decisiones
            actualizar_entrada(c.e1, CTRL_J1);
            if (cfg.modo == 1) actualizar_entrada(c.e2, CTRL_J2);
            mirar_al_rival(c.j1, c.j2);
            mirar_al_rival(c.j2, c.j1);
            controlar_jugador(c.j1, c.e1);
            if (cfg.modo == 1)      controlar_jugador(c.j2, c.e2);
            else if (cfg.modo == 3) controlar_muneco(c.j2, c.j1, c.muneco_modo, c.muneco_timer, c.cerebro, c.tarjetas);
            else                    controlar_ia(c.j2, c.j1, c.cerebro, c.tarjetas, 1);

            // 2) Físicas, estados y habilidades
            actualizar_personaje(c.j1);
            actualizar_personaje(c.j2);
            actualizar_habilidades(c.j1);
            actualizar_habilidades(c.j2);
            separar_cuerpos(c.j1, c.j2);

            // 3) Proyectiles: salen en el frame de lanzamiento (tarjetas de Isa, onda de Tomás)
            if (c.j1.estado == SHOOTING && c.j1.frame_timer == ATQ_TARJETA.frame_ini) lanzar_tarjeta(c.tarjetas, c.j1, 0);
            if (c.j2.estado == SHOOTING && c.j2.frame_timer == ATQ_TARJETA.frame_ini) lanzar_tarjeta(c.tarjetas, c.j2, 1);
            actualizar_tarjetas(c.tarjetas, c.j1, c.j2);

            // 4) Combate: hitbox del atacante vs hurtbox del defensor
            resolver_ataque(c.j1, c.j2);
            resolver_ataque(c.j2, c.j1);

            // 5) Cronómetro y fin de ronda (la práctica no tiene ni cronómetro ni K.O.)
            if (cfg.modo == 3) {
                int d = salud_antes - c.j2.salud;                // estadísticas del combo sobre el muñeco
                if (d > 0) { c.dano_combo += d; c.golpes_combo++; c.sin_dano = 0; c.dano_ult = c.dano_combo; c.golpes_ult = c.golpes_combo; }
                else if (++c.sin_dano > 60) { c.dano_combo = 0; c.golpes_combo = 0; }
                c.j1.energia = ENERGIA_MAX;                      // energía infinita
                c.j2.energia = ENERGIA_MAX;
                if (c.j1.salud < c.j1.salud_max / 2) c.j1.salud = c.j1.salud_max;    // nadie muere
                if (c.j2.salud < c.j2.salud_max / 2) c.j2.salud = c.j2.salud_max;
            } else {
                c.tiempo_frames--;
                if (c.j1.salud <= 0 || c.j2.salud <= 0 || c.tiempo_frames <= 0) terminar_ronda(c);
            }

        } else if (c.fase == FASE_KO) {
            // Cámara lenta justo después del K.O.: se simula solo 1 de cada 2 frames
            bool lento = c.fase_timer < 45;
            if (!lento || anim % 2 == 0) {
                actualizar_personaje(c.j1);
                actualizar_personaje(c.j2);
            }
            if (c.fase_timer >= 140) pasar_a_siguiente(c, cfg);

        } else {   // FASE_FIN
            actualizar_personaje(c.j1);
            actualizar_personaje(c.j2);
        }
    }

    // ---- Qué hacer al terminar el combate completo ----
    if (c.fase == FASE_FIN && nueva(TK_ENTER)) {
        reproducir(SND_OK);
        if (cfg.modo == 2) {
            if (c.gano_j1) {                                   // pasar al siguiente rival
                cfg.arc_pos++;
                if (cfg.arc_pos >= cfg.arc_total) { registrar_arcade(cfg); return PANT_ARCADE_FIN; }
                cfg.pj2 = cfg.arc_orden[cfg.arc_pos];
                cfg.fondo = (cfg.fondo + 1) % NUM_FONDOS;
                return PANT_VERSUS;
            }
            if (cfg.arc_continues > 0) {                       // continuar el mismo combate
                cfg.arc_continues--;
                iniciar_combate(c, cfg);
            } else {
                return PANT_MENU;                              // game over
            }
        } else {
            iniciar_combate(c, cfg);                           // revancha
        }
    }

    // ---- dibujo ----
    int tem = (g_temblor > 0) ? (g_temblor / 3 + 1) : 0;      // temblor de pantalla
    g_ox = (anim % 2) ? tem : -tem;
    g_oy = (anim % 3 == 0) ? tem / 2 : -(tem / 2);
    dibujar_fondo(cfg.fondo, anim);
    dibujar_personaje(c.j2, SUELO_Y, g_debug);
    dibujar_personaje(c.j1, SUELO_Y, g_debug);
    dibujar_tarjetas(c.tarjetas, g_debug);
    dibujar_chispas();
    dibujar_etiqueta_especial(c.j1);
    dibujar_etiqueta_especial(c.j2);
    g_ox = 0; g_oy = 0;                                        // el HUD no tiembla

    int seg = (c.tiempo_frames + FPS_JUEGO - 1) / FPS_JUEGO;
    if (seg < 0) seg = 0;
    dibujar_hud(c.j1, c.j2, seg, c.ronda, c.victorias1, c.victorias2, cfg);
    if (cfg.modo == 3) dibujar_panel_practica(c);

    // Carteles grandes
    if (c.fase == FASE_INTRO) {
        char buf[32];
        bool final_ronda = (c.victorias1 == RONDAS_PARA_GANAR - 1 && c.victorias2 == RONDAS_PARA_GANAR - 1);
        if (final_ronda) snprintf(buf, sizeof buf, "FINAL ROUND");
        else             snprintf(buf, sizeof buf, "ROUND %d", c.ronda);
        texto_grande_centrado(150, buf, final_ronda ? 5 : 7, Color{255, 220, 60});
        if (c.ronda == 1) {                                    // frases de entrada en la primera ronda
            dibujar_burbuja((int)c.j1.x, 205, c.j1.frase_entrada);
            dibujar_burbuja((int)c.j2.x, 205, c.j2.frase_entrada);
        }
    } else if (c.fase == FASE_PELEA && c.fase_timer < 45 && cfg.modo != 3) {
        texto_grande_centrado(140, "FIGHT!", 9, (c.fase_timer / 4) % 2 ? Color{255, 80, 70} : Color{255, 220, 60});
    } else if (c.fase == FASE_KO) {
        int esc = ((int)c.banner.size() <= 5) ? 10 : ((int)c.banner.size() <= 9 ? 7 : 5);
        texto_grande_centrado(140, c.banner, esc, Color{255, 80, 70});
    } else if (c.fase == FASE_FIN) {
        gfx_color(Color{0, 0, 0}); gfx_rect_lleno(130, 112, 670, 282);
        gfx_color(Color{255, 220, 40}); gfx_rect(130, 112, 670, 282);
        texto_grande_centrado(124, c.mensaje, 4, Color{255, 220, 40});
        if (c.ganador != "") texto_centrado(166, c.ganador, Color{255, 255, 255}, true);
        if (c.frase[0] != 0) texto_centrado(190, string("\"") + c.frase + "\"", Color{255, 220, 120});
        char buf[64];
        string hint;
        if (cfg.modo == 2) {
            if (c.gano_j1) hint = "ENTER: siguiente combate";
            else if (cfg.arc_continues > 0) {
                snprintf(buf, sizeof buf, "ENTER: continuar (quedan %d)", cfg.arc_continues);
                hint = buf;
            } else hint = "GAME OVER     ENTER: menu";
        } else hint = "ENTER: revancha     ESC: menu";
        texto_centrado(216, hint, Color{170, 170, 210});
        snprintf(buf, sizeof buf, "RONDAS  %d - %d", c.victorias1, c.victorias2);
        texto_centrado(244, buf, Color{255, 255, 255});
    }

    // Ayuda de controles (se arma con las teclas configuradas)
    gfx_color(Color{255, 255, 255});
    gfx_texto(10, ALTO_VENTANA - 64, resumen_controles(CTRL_J1, "P1"));
    if (cfg.modo == 1) gfx_texto(10, ALTO_VENTANA - 49, resumen_controles(CTRL_J2, "P2"));
    else if (cfg.modo == 3) gfx_texto(10, ALTO_VENTANA - 49, "PRACTICA: F3 cambia el muneco   F4 reinicia   F1 cajas de golpe");
    else {
        string s = string("CPU: ") + DIFICULTADES[c.cerebro.nivel].nombre;
        gfx_texto(10, ALTO_VENTANA - 49, s);
    }
    gfx_color(Color{255, 220, 120});
    gfx_texto(10, ALTO_VENTANA - 34, "COMBO: conecta y encadena   BLOQUEO: manten ATRAS   2 toques atras: paso rapido   AGARRE vence a la guardia");
    gfx_color(Color{255, 255, 255});
    gfx_texto(10, ALTO_VENTANA - 19, "P: pausa   F1: hitboxes   F2: FPS");

    // Panel de pausa
    if (c.pausa) {
        gfx_color(Color{0, 0, 0}); gfx_rect_lleno(190, 100, 610, 320);
        gfx_color(Color{255, 220, 40}); gfx_rect(190, 100, 610, 320); gfx_rect(193, 103, 607, 317);
        texto_grande_centrado(120, "PAUSA", 8, Color{255, 220, 60});
        texto_centrado(200, "P / ENTER: continuar", Color{255, 255, 255}, true);
        texto_centrado(222, "ESC: salir al menu", Color{255, 255, 255}, true);
        texto_centrado(252, "M: sonido    F1: hitboxes", Color{170, 170, 210});
        if (!g_foco) texto_centrado(284, "HAZ CLIC EN LA VENTANA DEL JUEGO PARA CONTINUAR", Color{255, 150, 150});
    }
    return sig;
}

// ============================================================================
// 14. PROGRAMA PRINCIPAL (la lógica corre a pasos fijos de 20 ms)
// ============================================================================
// TIEMPO FIJO: la lógica del juego avanza SIEMPRE a 50 pasos por segundo (PASO_MS),
// sin importar qué tan rápido o lento dibuje el equipo. Se acumula el tiempo real
// transcurrido y se ejecutan tantos pasos como "quepan". Si el equipo va lento, se
// ejecutan varios pasos seguidos y solo el último se dibuja (los demás no dibujan).
struct Reloj { double previo, acum; };

int reloj_pasos(Reloj& r, double ahora) {
    r.acum += ahora - r.previo;
    r.previo = ahora;
    double tope = PASO_MS * MAX_PASOS_SEGUIDOS;
    if (r.acum > tope) r.acum = tope;            // tras una pausa larga no se intenta recuperar todo
    int n = (int)(r.acum / PASO_MS);
    r.acum -= n * PASO_MS;
    return n;
}

int main() {
    srand((unsigned)time(0));
    vredimensiona(ANCHO_VENTANA, ALTO_VENTANA);
    crear_sonidos();
    iniciar_mando();

    Config cfg;
    cfg.modo = 0; cfg.dificultad = 1;          // 1 jugador, dificultad NORMAL
    cfg.pj1 = 0; cfg.pj2 = ID_PROFE; cfg.fondo = 0;
    cfg.arc_pos = 0; cfg.arc_total = 0; cfg.arc_continues = 0;
    cfg.arc_frames = 0; cfg.arc_seg = 0; cfg.arc_record = false;
    for (int i = 0; i < 10; i++) cfg.arc_orden[i] = 0;
    cargar_datos(cfg);                         // ajustes, controles y récords guardados

    Combate combate;
    limpiar_efectos();
    Pantalla pant = PANT_MENU;
    int anim = 0;

    Reloj reloj;
    reloj.previo = ahora_ms();
    reloj.acum = 0;
    double t_fps = reloj.previo;
    int cuenta_dib = 0, cuenta_log = 0, fps_dib = 0, fps_log = 0;
    bool ver_fps = false;

    while (pant != PANT_SALIR) {
        double ahora = ahora_ms();
        int pasos = reloj_pasos(reloj, ahora);
        if (pasos == 0) { espera(1); continue; }          // todavía no toca el siguiente paso

        for (int i = 0; i < pasos && pant != PANT_SALIR; i++) {
            bool dibujar = (i == pasos - 1);              // solo el último paso se dibuja
            g_dibujo_activo = dibujar;

            leer_teclado();                // también calcula g_foco (¿la ventana del juego está al frente?)
            tecla();                       // vacía la cola de eventos de MiniWin
            if (g_mando_activo && g_foco && !g_bloquear_mando) {   // el mando "escribe" en el arreglo de teclas
                bool en_menu = !(pant == PANT_COMBATE && !combate.pausa && combate.fase != FASE_FIN);
                leer_mandos();
                aplicar_mandos_cfg(cfg.modo, en_menu);
            }
            if (nueva('M')) { g_sonido = !g_sonido; reproducir(SND_OK); }
            if (nueva(TK_F2)) ver_fps = !ver_fps;

            Pantalla previa = pant;
            if (dibujar) borra();
            switch (pant) {
                case PANT_MENU:        pant = pantalla_menu(cfg, anim);          break;
                case PANT_SEL_J1:      pant = pantalla_seleccion(cfg, 1, anim);  break;
                case PANT_SEL_J2:      pant = pantalla_seleccion(cfg, 2, anim);  break;
                case PANT_SEL_FONDO:   pant = pantalla_fondo(cfg, anim);         break;
                case PANT_VERSUS:      pant = pantalla_versus(cfg, anim);        break;
                case PANT_COMBATE:     pant = frame_combate(combate, cfg, anim); break;
                case PANT_ARCADE_FIN:  pant = pantalla_arcade_fin(cfg, anim);    break;
                case PANT_AYUDA:       pant = pantalla_ayuda(anim);              break;
                case PANT_CONTROLES:   pant = pantalla_controles(cfg, anim);     break;
                default: break;
            }
            if (pant != previa) {                          // acciones al cambiar de pantalla
                if (pant == PANT_COMBATE) iniciar_combate(combate, cfg);
                if (pant == PANT_VERSUS) { g_versus_timer = 0; reproducir(SND_ROUND); }
                if (pant == PANT_ARCADE_FIN) reproducir(SND_VICTORIA);
                if (previa == PANT_COMBATE && cfg.modo == 3) g_debug = false;
            }
            cuenta_log++;
            anim++;

            if (dibujar) {
                gfx_color(Color{150, 150, 170});
                gfx_texto(ANCHO_VENTANA - 136, ALTO_VENTANA - 16, g_sonido ? "M: SONIDO ON" : "M: SONIDO OFF");
                if (ver_fps) {
                    char buf[48];
                    snprintf(buf, sizeof buf, "FPS %d  LOGICA %d/s", fps_dib, fps_log);
                    gfx_color(fps_log >= 48 ? Color{120, 255, 150} : Color{255, 150, 100});
                    gfx_texto(ANCHO_VENTANA / 2 - 80, ALTO_VENTANA - 16, buf);
                }
                if (!g_foco) {                             // aviso: el juego ignora el teclado sin foco
                    gfx_color(Color{0, 0, 0});
                    gfx_rect_lleno(0, ALTO_VENTANA / 2 - 22, ANCHO_VENTANA, ALTO_VENTANA / 2 + 22);
                    gfx_color(Color{255, 220, 40});
                    gfx_rect(0, ALTO_VENTANA / 2 - 22, ANCHO_VENTANA - 1, ALTO_VENTANA / 2 + 22);
                    texto_centrado(ALTO_VENTANA / 2 - 8, "VENTANA SIN FOCO - HAZ CLIC EN EL JUEGO PARA JUGAR", Color{255, 220, 120}, true);
                }
                refresca();
                cuenta_dib++;
            }
        }
        g_dibujo_activo = true;

        if (ahora - t_fps >= 1000.0) {                    // contadores de FPS (dibujo y lógica) por segundo
            fps_dib = cuenta_dib; fps_log = cuenta_log;
            cuenta_dib = 0; cuenta_log = 0;
            t_fps = ahora;
        }
    }

    guardar_datos(cfg);                                    // al salir se guardan los ajustes
    vcierra();
    return 0;
}
