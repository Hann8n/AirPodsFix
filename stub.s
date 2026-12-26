@ Runs inside BTServer in place of its two calls to the media send routine (handle, header).
@ Rewrites the RTP timestamp in header[4..7] from milliseconds to 44.1 kHz samples.
@ state: 0 last sequence|0x10000, 4 last timestamp, 8 samples in last packet, 12 last time, 16 packets, 20 gaps, 24 last payload byte, 28 playback state (1 = playing): iOS's latest report or the latest press; the rest is kept by aap.c: 32 what the last press asked for, 36 its time, 40 presses, 44 the last eight times
.syntax unified
.thumb
.globl _stub
_stub:
  push {r0, r1, r4, r5, r6, r7, r8, lr}
  mov r4, r1
  ldrb r2, [r4]
  lsrs r2, r2, #6
  cmp r2, #2
  bne out
  ldr r3, clock
  blx r3
  lsrs r6, r0, #10            @ time in units of 1024 ticks at 24 MHz (42.7 us)
  orr.w r6, r6, r1, lsl #22
  ldr r5, state
  ldrb r0, [r4, #2]
  ldrb r1, [r4, #3]
  orr.w r7, r1, r0, lsl #8
  orr r7, r7, #0x10000
  ldr r0, [r5]
  cmp r0, r7                  @ a retry of the same packet keeps its timestamp
  beq same
  cbz r0, first
  ldr r1, [r5, #12]
  subs r1, r6, r1
  movw r2, #2344              @ 100 ms
  cmp r1, r2
  bls contiguous
  ldr r2, rate                @ sending paused: move on by the time that passed
  umull r2, r3, r1, r2
  lsrs r2, r2, #16
  orr.w r2, r2, r3, lsl #16
  ldr r0, [r5, #20]
  adds r0, #1
  str r0, [r5, #20]
  b add
contiguous:
  ldr r2, [r5, #8]
add:
  ldr r0, [r5, #4]
  adds r0, r0, r2
  str r0, [r5, #4]
first:
  str r7, [r5]
  str r6, [r5, #12]
  ldr r0, [r5, #16]
  adds r0, #1
  str r0, [r5, #16]
  mov.w r2, #1024             @ AAC: one frame a packet
  ldr r0, [r4, #0x1c]
  cbz r0, store
  ldr r1, [r4, #0x18]
  cmp r1, #4
  blo store
  ldrb r1, [r0]
  str r1, [r5, #24]
  cmp r1, #0x9c
  bne store
  ldrb r1, [r0, #1]           @ SBC: frames * blocks * subbands
  ubfx r2, r1, #4, #2
  adds r2, #1
  lsls r2, r2, #4
  lsls r1, r1, #31
  it ne
  lslne r2, r2, #1
  ldrb r1, [r4, #12]
  and r1, r1, #15
  muls r2, r1, r2
store:
  str r2, [r5, #8]
same:
  ldr r0, [r5, #4]
  rev r0, r0
  str r0, [r4, #4]
out:
  pop.w {r0, r1, r4, r5, r6, r7, r8, lr}
  ldr.w r12, send
  bx r12

@ iOS is about to tell the headphones the playback state (r6): remember it, then make the call this replaced.
.globl _heard
.thumb_func
_heard:
  ldr r1, state
  str r6, [r1, #28]
  ldr.w r12, lock
  bx r12

@ iOS is about to act on a button from the headphones: aap.c decides.
.globl _event
.thumb_func
_event:
  ldr.w r12, event
  bx r12
@ iOS names headphones to the audio system: r8 the name (std::string), r11 where it goes. aap.c may shorten it.
.globl _named
.thumb_func
_named:
  push {r0, lr}
  mov r0, r8
  ldr.w r12, named
  cmp.w r12, #0
  it ne
  blxne r12
  pop.w {r0, lr}
  mov r1, r8
  bx r11
.p2align 2
rate:  .long 123313           @ 44100 * 1024 / 24000000 in 16.16
.globl _lits
_lits:
clock: .long 0
state: .long 0
send:  .long 0
lock:  .long 0
event: .long 0
named: .long 0
