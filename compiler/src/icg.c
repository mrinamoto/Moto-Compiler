/* ============================================================
 *  icg.c  —  PHASE 4 : Intermediate Code Generation
 *  Lowers the AST into three-address quadruples.
 * ============================================================ */
#include "ir.h"

void ir_init(IR *ir) {
  ir->cap = 128;
  ir->n = 0;
  ir->q = (Quad *)calloc(ir->cap, sizeof(Quad));
}

void ir_emit(IR *ir, const char *op, const char *a, const char *b, const char *r) {
  if (ir->n == ir->cap) {
    ir->cap *= 2;
    ir->q = (Quad *)realloc(ir->q, ir->cap * sizeof(Quad));
    memset(ir->q + ir->n, 0, (ir->cap - ir->n) * sizeof(Quad));
  }
  Quad *q = &ir->q[ir->n++];
  memset(q, 0, sizeof *q);
  if ((op && strlen(op) >= sizeof q->op) || (a && strlen(a) >= sizeof q->a) ||
      (b && strlen(b) >= sizeof q->b) || (r && strlen(r) >= sizeof q->r)) {
    diag_add("codegen", "error", 1, 1,
             "Intermediate-code operand exceeds the supported limit",
             "Intermediate-code operand নির্ধারিত সীমার চেয়ে বড়");
  }
  snprintf(q->op, sizeof q->op, "%s", op);
  snprintf(q->a, sizeof q->a, "%s", a ? a : "");
  snprintf(q->b, sizeof q->b, "%s", b ? b : "");
  snprintf(q->r, sizeof q->r, "%s", r ? r : "");
}

void ir_print(IR *ir, Buf *out) {
  int idx = 0;
  for (int i = 0; i < ir->n; i++) {
    Quad *q = &ir->q[i];
    if (q->dead) continue;
    if (!strcmp(q->op, "label"))      { buf_printf(out, "%s:\n", q->a); continue; }
    if (!strcmp(q->op, "func"))       { buf_printf(out, "\nfunc %s:\n", q->a); continue; }
    if (!strcmp(q->op, "endfunc"))    { buf_printf(out, "endfunc %s\n", q->a); continue; }
    buf_printf(out, "%4d |  ", ++idx);
    if      (!strcmp(q->op, "="))       buf_printf(out, "%s = %s\n", q->r, q->a);
    else if (!strcmp(q->op, "goto"))    buf_printf(out, "goto %s\n", q->a);
    else if (!strcmp(q->op, "iffalse")) buf_printf(out, "ifFalse %s goto %s\n", q->a, q->b);
    else if (!strcmp(q->op, "param"))   buf_printf(out, "param %s\n", q->a);
    else if (!strcmp(q->op, "call"))    buf_printf(out, "%s = call %s, %s\n", q->r, q->a, q->b);
    else if (!strcmp(q->op, "ret"))     buf_printf(out, "return %s\n", q->a);
    else if (!strcmp(q->op, "load"))    buf_printf(out, "%s = %s[%s]\n", q->r, q->a, q->b);
    else if (!strcmp(q->op, "store"))   buf_printf(out, "%s[%s] = %s\n", q->r, q->a, q->b);
    else if (!strcmp(q->op, "neg"))     buf_printf(out, "%s = -%s\n", q->r, q->a);
    else if (!strcmp(q->op, "not"))     buf_printf(out, "%s = !%s\n", q->r, q->a);
    else                                buf_printf(out, "%s = %s %s %s\n", q->r, q->a, q->op, q->b);
  }
  if (!idx) buf_puts(out, "(no intermediate code generated)\n");
}

/* ---------------- generation ---------------- */
static IR *I;
static int t_id, l_id;
static char brk_lbl[64][32], cnt_lbl[64][32];
static int  loop_top;

static char *new_temp(void) {
  static char b[32];
  snprintf(b, sizeof b, "t%d", ++t_id);
  return b;
}
static char *new_label(void) {
  static char b[32];
  snprintf(b, sizeof b, "L%d", ++l_id);
  return b;
}

static void gen_stmt(Node *n);
static const char *gen_expr(Node *n, char *out);
static const char *gen_expr_name(Node *n, char *out) { return gen_expr(n, out); }

/* textual operand name for a variable / element / member reference */
static void flat_name(Node *n, char *out, size_t cap) {
  char base[IR_OPERAND_CAP], ix[IR_OPERAND_CAP];
  if (!n) { out[0] = '\0'; return; }
  switch (n->kind) {
    case N_VAR: snprintf(out, cap, "%s", n->sval); return;
    case N_MEMBER:
      flat_name(n->kids[0], base, sizeof base);
      if (snprintf(out, cap, "%s%s%s", base, n->ival ? "->" : ".", n->sval) >= (int)cap)
        diag_add("codegen", "error", n->line, n->col,
                 "Member reference exceeds the supported IR operand length",
                 "Member reference IR operand সীমার চেয়ে বড়");
      return;
    case N_INDEX:
      if (n->kids[1]) flat_name(n->kids[1], base, sizeof base);
      else snprintf(base, sizeof base, "%s", n->sval);
      gen_expr_name(n->kids[0], ix);
      if (snprintf(out, cap, "%s[%s]", base, ix) >= (int)cap)
        diag_add("codegen", "error", n->line, n->col,
                 "Array reference exceeds the supported IR operand length",
                 "Array reference IR operand সীমার চেয়ে বড়");
      return;
    default: snprintf(out, cap, "%s", n->sval ? n->sval : "?"); return;
  }
}

static const char *gen_expr(Node *n, char *out) {
  if (!n) { out[0] = '\0'; return out; }
  switch (n->kind) {
    case N_NUM:  snprintf(out, IR_OPERAND_CAP, "%ld", n->ival); return out;
    case N_FNUM: snprintf(out, IR_OPERAND_CAP, "%g", n->fval);  return out;
    case N_CHAR: snprintf(out, IR_OPERAND_CAP, "%ld", n->ival); return out;
    case N_STR:  snprintf(out, IR_OPERAND_CAP, "\"%s\"", n->sval); return out;
    case N_VAR:  snprintf(out, IR_OPERAND_CAP, "%s", n->sval);  return out;

    case N_INDEX: {
      char ix[IR_OPERAND_CAP], base[IR_OPERAND_CAP];
      gen_expr(n->kids[0], ix);
      if (n->kids[1]) flat_name(n->kids[1], base, sizeof base);
      else snprintf(base, sizeof base, "%s", n->sval);
      char *t = new_temp();
      ir_emit(I, "load", base, ix, t);
      snprintf(out, IR_OPERAND_CAP, "%s", t);
      return out;
    }
    case N_MEMBER: {
      char nm[IR_OPERAND_CAP];
      flat_name(n, nm, sizeof nm);
      char *t = new_temp();
      ir_emit(I, "=", nm, "", t);
      snprintf(out, IR_OPERAND_CAP, "%s", t);
      return out;
    }
    case N_BIN: {
      char a[IR_OPERAND_CAP], b[IR_OPERAND_CAP];
      if (!strcmp(n->sval, "&&") || !strcmp(n->sval, "||")) {
        char result[32], first[32], second[32], done[32];
        snprintf(result, sizeof result, "%s", new_temp());
        snprintf(first, sizeof first, "%s", new_label());
        snprintf(done, sizeof done, "%s", new_label());
        gen_expr(n->kids[0], a);
        if (!strcmp(n->sval, "&&")) {
          ir_emit(I, "iffalse", a, first, "");
          gen_expr(n->kids[1], b);
          ir_emit(I, "iffalse", b, first, "");
          ir_emit(I, "=", "1", "", result);
          ir_emit(I, "goto", done, "", "");
          ir_emit(I, "label", first, "", "");
          ir_emit(I, "=", "0", "", result);
        } else {
          snprintf(second, sizeof second, "%s", new_label());
          ir_emit(I, "iffalse", a, second, "");
          ir_emit(I, "=", "1", "", result);
          ir_emit(I, "goto", done, "", "");
          ir_emit(I, "label", second, "", "");
          gen_expr(n->kids[1], b);
          ir_emit(I, "iffalse", b, first, "");
          ir_emit(I, "=", "1", "", result);
          ir_emit(I, "goto", done, "", "");
          ir_emit(I, "label", first, "", "");
          ir_emit(I, "=", "0", "", result);
        }
        ir_emit(I, "label", done, "", "");
        snprintf(out, IR_OPERAND_CAP, "%s", result);
        return out;
      }
      gen_expr(n->kids[0], a);
      gen_expr(n->kids[1], b);
      char *t = new_temp();
      ir_emit(I, n->sval, a, b, t);
      snprintf(out, IR_OPERAND_CAP, "%s", t);
      return out;
    }
    case N_UN: {
      char a[IR_OPERAND_CAP];
      if (!strcmp(n->sval, "++") || !strcmp(n->sval, "--")) {
        char vn[IR_OPERAND_CAP];
        flat_name(n->kids[0], vn, sizeof vn);
        const char *v = vn;
        char *t = new_temp();
        ir_emit(I, n->sval[0] == '+' ? "+" : "-", v, "1", t);
        ir_emit(I, "=", t, "", v);
        snprintf(out, IR_OPERAND_CAP, "%s", v);
        return out;
      }
      gen_expr(n->kids[0], a);
      if (!strcmp(n->sval, "&")) {
        char nm[IR_OPERAND_CAP];
        flat_name(n->kids[0], nm, sizeof nm);
        if (snprintf(out, IR_OPERAND_CAP, "&%s", nm) >= IR_OPERAND_CAP)
          diag_add("codegen", "error", n->line, n->col,
                   "Address operand exceeds the supported IR operand length",
                   "Address operand IR সীমার চেয়ে বড়");
        return out;
      }
      if (!strcmp(n->sval, "*")) { char *td = new_temp(); ir_emit(I, "load", a, "0", td);
                                   snprintf(out, IR_OPERAND_CAP, "%s", td); return out; }
      char *t = new_temp();
      ir_emit(I, !strcmp(n->sval, "-") ? "neg" : "not", a, "", t);
      snprintf(out, IR_OPERAND_CAP, "%s", t);
      return out;
    }
    case N_ASSIGN: {
      char v[IR_OPERAND_CAP];
      gen_expr(n->kids[1], v);
      Node *lhs = n->kids[0];
      if (lhs->kind == N_INDEX) {
        char ix[IR_OPERAND_CAP], base[IR_OPERAND_CAP];
        gen_expr(lhs->kids[0], ix);
        if (lhs->kids[1]) flat_name(lhs->kids[1], base, sizeof base);
        else snprintf(base, sizeof base, "%s", lhs->sval);
        ir_emit(I, "store", ix, v, base);
        snprintf(out, IR_OPERAND_CAP, "%s", v);
      } else {
        char nm[IR_OPERAND_CAP];
        flat_name(lhs, nm, sizeof nm);
        ir_emit(I, "=", v, "", nm);
        snprintf(out, IR_OPERAND_CAP, "%s", nm);
      }
      return out;
    }
    case N_CALL: {
      int argc = 0;
      char a[IR_OPERAND_CAP];
      for (Node *x = n->kids[0]; x; x = x->next) {
        gen_expr(x, a);
        ir_emit(I, "param", a, "", "");
        argc++;
      }
      char cnt[16];
      snprintf(cnt, sizeof cnt, "%d", argc);
      char *t = new_temp();
      ir_emit(I, "call", n->sval, cnt, t);
      snprintf(out, IR_OPERAND_CAP, "%s", t);
      return out;
    }
    default: out[0] = '\0'; return out;
  }
}

static void gen_stmt(Node *n) {
  char a[IR_OPERAND_CAP];
  for (; n; n = n->next) {
    switch (n->kind) {
      case N_VARDECL:
        if (n->kids[0]) { gen_expr(n->kids[0], a); ir_emit(I, "=", a, "", n->sval); }
        break;
      case N_EXPRSTMT: gen_expr(n->kids[0], a); break;
      case N_BLOCK:    gen_stmt(n->kids[0]); break;
      case N_IF: {
        char lelse[32], lend[32];
        snprintf(lelse, sizeof lelse, "%s", new_label());
        gen_expr(n->kids[0], a);
        ir_emit(I, "iffalse", a, lelse, "");
        gen_stmt(n->kids[1]);
        if (n->kids[2]) {
          snprintf(lend, sizeof lend, "%s", new_label());
          ir_emit(I, "goto", lend, "", "");
          ir_emit(I, "label", lelse, "", "");
          gen_stmt(n->kids[2]);
          ir_emit(I, "label", lend, "", "");
        } else {
          ir_emit(I, "label", lelse, "", "");
        }
        break;
      }
      case N_WHILE: {
        char ltop[32], lend[32];
        snprintf(ltop, sizeof ltop, "%s", new_label());
        snprintf(lend, sizeof lend, "%s", new_label());
        ir_emit(I, "label", ltop, "", "");
        gen_expr(n->kids[0], a);
        ir_emit(I, "iffalse", a, lend, "");
        snprintf(brk_lbl[loop_top], 32, "%s", lend);
        snprintf(cnt_lbl[loop_top], 32, "%s", ltop);
        loop_top++;
        gen_stmt(n->kids[1]);
        loop_top--;
        ir_emit(I, "goto", ltop, "", "");
        ir_emit(I, "label", lend, "", "");
        break;
      }
      case N_FOR: {
        char ltop[32], lend[32], lstep[32];
        snprintf(ltop, sizeof ltop, "%s", new_label());
        snprintf(lstep, sizeof lstep, "%s", new_label());
        snprintf(lend, sizeof lend, "%s", new_label());
        if (n->kids[0]) {
          if (n->kids[0]->kind == N_VARDECL) gen_stmt(n->kids[0]);
          else gen_expr(n->kids[0], a);
        }
        ir_emit(I, "label", ltop, "", "");
        if (n->kids[1]) { gen_expr(n->kids[1], a); ir_emit(I, "iffalse", a, lend, ""); }
        snprintf(brk_lbl[loop_top], 32, "%s", lend);
        snprintf(cnt_lbl[loop_top], 32, "%s", lstep);
        loop_top++;
        gen_stmt(n->kids[3]);
        loop_top--;
        ir_emit(I, "label", lstep, "", "");
        if (n->kids[2]) gen_expr(n->kids[2], a);
        ir_emit(I, "goto", ltop, "", "");
        ir_emit(I, "label", lend, "", "");
        break;
      }
      case N_RETURN:
        if (n->kids[0]) { gen_expr(n->kids[0], a); ir_emit(I, "ret", a, "", ""); }
        else ir_emit(I, "ret", "", "", "");
        break;
      case N_BREAK:
        if (loop_top) ir_emit(I, "goto", brk_lbl[loop_top - 1], "", "");
        break;
      case N_CONTINUE:
        if (loop_top) ir_emit(I, "goto", cnt_lbl[loop_top - 1], "", "");
        break;
      default: break;
    }
  }
}

void icg_generate(Node *root, IR *ir) {
  I = ir;
  t_id = l_id = 0;
  loop_top = 0;
  if (!root) return;
  char a[IR_OPERAND_CAP];
  for (Node *e = root->kids[0]; e; e = e->next) {
    if (e->kind == N_VARDECL) {
      if (e->kids[0]) { gen_expr(e->kids[0], a); ir_emit(I, "=", a, "", e->sval); }
      continue;
    }
    if (e->kind != N_FUNC) continue;
    ir_emit(I, "func", e->sval, "", "");
    for (Node *p = e->kids[0]; p; p = p->next)
      ir_emit(I, "=", "<arg>", "", p->sval);
    gen_stmt(e->kids[1]->kids[0]);
    ir_emit(I, "endfunc", e->sval, "", "");
  }
}
