// Braço plotter: desenhe retas escrevendo comandos.
// Só mexa na função desenho() lá embaixo. Depois: Carregar (seta) no Arduino IDE.
// Para desenhar de novo, aperte o botão RESET da placa.
//
// Folha: x vai de 0 a 175 (esquerda -> direita), y vai de 0 a 48 (baixo -> cima). Medidas em milímetros.
//
//   comeco(x, y);   vai até o ponto (x, y) SEM desenhar de propósito: só o ponto de partida
//   linha(x, y);    desenha uma reta do ponto onde a caneta está até (x, y)
//
// O braço não levanta a caneta: faça um desenho de um traço só.
// Antes de mexer, a placa confere o desenho inteiro. Se algum ponto estiver fora da folha, o braço NÃO se mexe,
// a luz L da placa fica piscando e o Monitor Serial (57600) diz qual ponto está errado.

#include <Servo.h>

// ========== CALIBRAÇÃO ==========
const float AJUSTE_OMBRO = 0;      // graus. Reta torta/girada? Some ou subtraia de 1 em 1 até acertar
const float AJUSTE_COTOVELO = 0;   // graus. Desenho muito perto ou longe do braço? Mexa aqui
const float FOLHA_DISTANCIA = 153; // mm: da borda de baixo da prancha (lado dos servos) até o início do desenho
const float FOLGA = 1.0;           // graus. Reta de ida e volta virou duas retas lado a lado? Aumente de 0.5 em 0.5
// =====================================================

// ---------- NÃO MEXER (medidas do braço, iguais ao resto do projeto) ----------
const int PINO_OMBRO = 9;
const int PINO_COTOVELO = 8;
const float L1 = 108.1, L2 = 106.0;                    // tamanho dos dois segmentos (mm)
const float BASE_X = 116.0, BASE_Y = 8.0;              // eixo do ombro na mesa (mm)
const float SINAL1 = 1.047, OFFSET1 = 4.5 - AJUSTE_OMBRO;   // servo -> ângulo da junta 1
const float SINAL2 = 0.877, OFFSET2 = 135.0 - AJUSTE_COTOVELO; // servo -> ângulo da junta 2
const float FOLHA_X0 = 24.0, FOLHA_Y0 = FOLHA_DISTANCIA; // canto de baixo à esquerda da folha (mm na mesa)
const float FOLHA_L = 175.0, FOLHA_A = 48.0;           // largura e altura da folha (mm)
const float PASSO_MM = 1.0;                            // a reta é feita de passinhos de 1 mm
const int ESPERA_MS = 15;                              // pausa por passinho (maior = mais devagar)

Servo ombro, cotovelo;
float atualX = 0, atualY = 0;
bool ligado = false;
float ultimo1 = -1, ultimo2 = -1;   // último ângulo pedido a cada servo
int sentido1 = 0, sentido2 = 0;     // para onde cada servo andou por último: +1, -1 ou 0

// Engrenagem e zona morta do servo fazem ele parar um pouco antes do alvo, sempre do lado de onde veio.
// Compensa empurrando o pedido FOLGA graus no sentido em que o servo está andando.
float compensa(float s, float &ultimo, int &sentido) {
  if (ultimo >= 0 && s > ultimo + 0.01) sentido = 1;
  else if (ultimo >= 0 && s < ultimo - 0.01) sentido = -1;
  ultimo = s;
  return constrain(s + sentido * FOLGA, 0, 180);
}

// Calcula os ângulos dos servos para a caneta chegar em (x, y). Devolve false se não alcança.
bool angulos(float x, float y, float &s1, float &s2) {
  float dx = FOLHA_X0 + x - BASE_X, dy = FOLHA_Y0 + y - BASE_Y;
  float c2 = (dx * dx + dy * dy - L1 * L1 - L2 * L2) / (2 * L1 * L2);
  if (c2 < -1 || c2 > 1) return false;
  float j2 = -acos(c2);                                // cotovelo sempre dobra para a esquerda
  float j1 = atan2(dy, dx) - atan2(L2 * sin(j2), L1 + L2 * cos(j2));
  s1 = j1 * RAD_TO_DEG / SINAL1 + OFFSET1;
  s2 = j2 * RAD_TO_DEG / SINAL2 + OFFSET2;
  return s1 >= 0 && s1 <= 180 && s2 >= 0 && s2 <= 180;
}

bool dentro(float x, float y) {
  float s1, s2;
  return x >= 0 && x <= FOLHA_L && y >= 0 && y <= FOLHA_A && angulos(x, y, s1, s2);
}

bool conferindo = false;   // true = só confere os pontos, sem mexer o braço

// O "assert": ponto fora da folha para tudo. Nada mexe, a luz L pisca para sempre (aperte RESET depois de corrigir).
void confere(float x, float y) {
  if (dentro(x, y)) return;
  Serial.print("ERRO: ponto fora da folha: ");
  Serial.print(x); Serial.print(", "); Serial.println(y);
  Serial.println("Use x de 0 a 175 e y de 0 a 48. Corrija e carregue de novo.");
  pinMode(LED_BUILTIN, OUTPUT);
  while (true) { digitalWrite(LED_BUILTIN, HIGH); delay(200); digitalWrite(LED_BUILTIN, LOW); delay(200); }
}

// Manda o braço para (x, y) de uma vez.
bool vaiPara(float x, float y) {
  float s1, s2;
  if (!dentro(x, y)) return false;
  angulos(x, y, s1, s2);
  s1 = compensa(s1, ultimo1, sentido1);
  s2 = compensa(s2, ultimo2, sentido2);
  ombro.writeMicroseconds(500 + s1 / 180.0 * 1900);
  cotovelo.writeMicroseconds(500 + s2 / 180.0 * 1900);
  if (!ligado) {                                       // os servos só ligam no primeiro ponto
    ombro.attach(PINO_OMBRO, 500, 2400);
    cotovelo.attach(PINO_COTOVELO, 500, 2400);
    ligado = true;
  }
  atualX = x; atualY = y;
  return true;
}

void comeco(float x, float y) {
  confere(x, y);
  if (conferindo) { atualX = x; atualY = y; return; }
  vaiPara(x, y);
  delay(1000);
}

void linha(float x, float y) {
  confere(x, y);
  if (conferindo) { atualX = x; atualY = y; return; }
  float dx = x - atualX, dy = y - atualY;
  int passos = max(1, (int)(sqrt(dx * dx + dy * dy) / PASSO_MM));
  float x0 = atualX, y0 = atualY;
  for (int i = 1; i <= passos; i++) {
    if (!vaiPara(x0 + dx * i / passos, y0 + dy * i / passos)) return;
    delay(ESPERA_MS);
  }
}
// ------------------------------------------------------------------------------

// ========== SEU DESENHO COMEÇA AQUI ==========
void desenho() {
  comeco(60, 5);    // ponto de partida
  linha(100, 5);    // reta para a direita
  linha(100, 45);   // reta para cima
  linha(60, 45);    // reta para a esquerda
  linha(60, 5);     // reta para baixo: fechou o quadrado!

  // Desafio: zigue-zague com for (tire as // para testar)
  // comeco(60, 10);
  // for (int i = 0; i < 5; i++) {
  //   linha(60 + i * 20, 40);
  //   linha(70 + i * 20, 10);
  // }
}
// ========== SEU DESENHO TERMINA AQUI ==========

void setup() {
  Serial.begin(57600);
  conferindo = true;   // 1ª vez: só confere todos os pontos (a folha é um retângulo: pontas dentro = reta dentro)
  desenho();
  conferindo = false;  // 2ª vez: desenha de verdade
  Serial.println("Desenho conferido, desenhando...");
  desenho();
}

void loop() {}
