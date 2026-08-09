/* ir.h : quadruple based three-address code (phases 4-6) */
#ifndef BHASHAC_IR_H
#define BHASHAC_IR_H

#include "ast.h"

#define IR_OPERAND_CAP 1024

typedef struct {
  char op[16];   /* = + - * / % < > <= >= == != && || label goto iffalse
                    param call ret func endfunc load store cast          */
  char a[IR_OPERAND_CAP];
  char b[IR_OPERAND_CAP];
  char r[IR_OPERAND_CAP];
  int  dead;
} Quad;

typedef struct {
  Quad *q;
  int   n, cap;
} IR;

void ir_init(IR *ir);
void ir_emit(IR *ir, const char *op, const char *a, const char *b, const char *r);
void ir_print(IR *ir, Buf *out);

/* PHASE 4 */
void icg_generate(Node *root, IR *ir);
/* PHASE 5 — returns a human readable optimisation report */
void optimize(IR *in, IR *out, Buf *report);
/* PHASE 6 */
extern int g_regs_used;
extern int g_spills;
void codegen(IR *ir, Buf *out);

#endif
