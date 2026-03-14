#ifndef IRQ_H
#define IRQ_H

#include <stdint.h>

extern volatile uint64_t timer_ticks;

void irq_install(void);
void pit_init(uint32_t frequency_hz);

#endif
