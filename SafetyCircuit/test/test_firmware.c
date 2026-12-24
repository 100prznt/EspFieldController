// Laesst die echte Firmware in simavr laufen und prueft die Ausgaenge.
#include <simavr/avr_ioport.h>
#include <simavr/sim_avr.h>
#include <simavr/sim_elf.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static avr_t *avr;
static elf_firmware_t fw;
static int en1, en2, wd_run = 1, wd_level, wd_period = 250, checks;
static long ms;
static double on1, on2, longest, cur;
static int both;

#define CHECK(c) do { checks++; if (!(c)) { printf("FEHLER Zeile %d bei %.1f s: %s (on1=%.1f on2=%.1f)\n", __LINE__, ms / 1000.0, #c, on1, on2); exit(1); } } while (0)

static void pin(int n, int v) {
  // Extern getrieben, sonst ueberschreibt simavr den Pegel mit dem internen Pull-up
  static uint8_t levels;
  levels = v ? levels | 1 << n : levels & ~(1 << n);
  avr_ioport_external_t ext = {.name = 'B', .mask = 0x19, .value = levels};
  avr_ioctl(avr, AVR_IOCTL_IOPORT_SET_EXTERNAL('B'), &ext);
  avr_raise_irq(avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ('B'), n), v);
}
static int out(int n) { return (avr->data[0x38] >> n) & 1 && (avr->data[0x37] >> n) & 1; }  // PORTB & DDRB
#define CH1 out(2)
#define CH2 out(1)

static void run(double sec) {
  for (long end = ms + (long) (sec * 1000); ms < end; ms++) {
    if (wd_run && ms % wd_period == 0)
      pin(0, wd_level ^= 1);
    pin(3, en1);
    pin(4, en2);
    avr_cycle_count_t stop = avr->cycle + 1000;
    while (avr->cycle < stop) {
      int st = avr_run(avr);
      if (st == cpu_Done || st == cpu_Crashed) { printf("CPU abgestuerzt\n"); exit(1); }
    }
    on1 += CH1 / 1000.0;
    on2 += CH2 / 1000.0;
    cur = CH1 || CH2 ? cur + 0.001 : 0;
    if (cur > longest) longest = cur;
    both |= CH1 && CH2;
  }
}
static void clear(void) { on1 = on2 = longest = cur = 0; }
static void power_on(void) {
  avr = avr_make_mcu_by_name("attiny25");
  avr_init(avr);
  avr->log = 1;
  avr_load_firmware(avr, &fw);
  avr->frequency = 1000000;
  avr->data[0x54] = 1;  // MCUSR.PORF
  en1 = en2 = 0; wd_run = 1; wd_period = 250;
  clear();
}
static void ext_reset(void) {  // Freigabe kurz weg: SRAM bleibt erhalten
  uint8_t ram[128];
  memcpy(ram, avr->data + 0x60, sizeof ram);
  avr_reset(avr);
  memcpy(avr->data + 0x60, ram, sizeof ram);
  avr->data[0x54] = 2;  // MCUSR.EXTRF
}

int main(int argc, char **argv) {
  if (argc < 2 || elf_read_firmware(argv[1], &fw)) return 1;

  // Normalbetrieb, Umschaltsperre nach dem Start
  power_on(); run(20); en1 = 1; run(5); CHECK(!CH1);
  run(30); CHECK(!CH1);                               // abgelehnt bleibt abgelehnt
  en1 = 0; run(1); en1 = 1; run(0.2); CHECK(CH1); CHECK(!CH2);
  en1 = 0; run(0.1); CHECK(!CH1);
  // Umschaltzeit
  run(10); en2 = 1; run(1); CHECK(!CH2); en2 = 0; run(25); en2 = 1; run(1); CHECK(CH2);
  // Beide angefordert: beide aus, bleibt aus bis beide neu angefordert
  en1 = 1; run(0.1); CHECK(!CH1 && !CH2); en1 = 0; run(40); CHECK(!CH1 && !CH2);

  // Maximale Einschaltdauer
  power_on(); run(35); en1 = 1; run(200); CHECK(on1 > 70 && on1 < 76); CHECK(!CH1);

  // Watchdog bleibt aus (High und Low), Wiederanlauf nur nach neuer Anforderung
  for (int lvl = 0; lvl < 2; lvl++) {
    power_on(); run(35); en1 = 1; run(1); CHECK(CH1);
    while (wd_level != lvl) run(0.01);
    wd_run = 0; run(2.2); CHECK(!CH1);
    wd_run = 1; run(5); CHECK(!CH1);
    en1 = 0; run(1); en1 = 1; run(0.5); CHECK(CH1);
  }
  // Nie ein Watchdog oder Stoerfrequenz
  power_on(); wd_run = 0; run(35); en1 = 1; run(3); CHECK(on1 == 0);
  power_on(); wd_period = 20; run(35); en1 = 1; run(3); CHECK(on1 == 0);

  // Laufzeitkonto: Dauertakten 60 s an / 6 s aus wird begrenzt
  power_on(); run(35);
  for (int i = 0; i < 20; i++) { en1 = 1; run(60); en1 = 0; run(6); }
  CHECK(on1 > 175 && on1 < 330);
  // ... und ueberlebt einen Reset durch die Freigabe
  en1 = 1; run(60); en1 = 0; ext_reset(); run(35); clear(); en1 = 1; run(60); CHECK(on1 < 25);
  // Normaler Dosierbetrieb (60 s / 10 min) wird nicht beschnitten
  power_on(); run(35); clear();
  for (int i = 0; i < 6; i++) { en1 = 1; run(60); en1 = 0; run(600); }
  CHECK(on1 > 359 && on1 < 361);

  CHECK(!both);
  printf("Firmware: %d Pruefungen OK\n", checks);
  return 0;
}
