/* ============================================================
 *  semantic.c  —  PHASE 3 : Semantic Analysis
 *  Scope + type checking, struct registration, symbol table
 *  construction and a human readable annotation log for the UI.
 * ============================================================ */
#include "ast.h"
#include "symtab.h"

static Buf *LOG;
static int  cur_ret_type = T_INT;
static int  cur_ret_ptr = 0;
static int  cur_ret_sid = -1;
static int  loop_depth = 0;

static int is_print(const char *n) {
  return !strcmp(n, "printf") || !strcmp(n, "দেখাও") || !strcmp(n, "লেখো");
}
static int is_scan(const char *n) {
  return !strcmp(n, "scanf") || !strcmp(n, "নাও") || !strcmp(n, "পড়ো");
}
static int is_builtin(const char *n) { return is_print(n) || is_scan(n); }

static void err(Node *at, const char *en, const char *bn) {
  diag_add("semantic", "error", at ? at->line : 1, at ? at->col : 1, en, bn);
}
static void warn(Node *at, const char *en, const char *bn) {
  diag_add("semantic", "warning", at ? at->line : 1, at ? at->col : 1, en, bn);
}

static int compatible(int expected, int expected_ptr, int expected_sid, Node *actual) {
  if (!actual || actual->etype == T_ERR) return 1;
  if (expected_ptr) {
    if (actual->etype == T_STR && expected == T_CHAR) return 1;
    if (!actual->ptr && !actual->is_arr) return 0;
    return actual->etype == expected &&
           (expected != T_STRUCT || actual->sid == expected_sid);
  }
  if (actual->ptr || actual->is_arr) return 0;
  if (expected == T_STRUCT)
    return actual->etype == T_STRUCT && actual->sid == expected_sid;
  if ((expected == T_INT || expected == T_FLOAT || expected == T_CHAR) &&
      (actual->etype == T_INT || actual->etype == T_FLOAT || actual->etype == T_CHAR))
    return 1;
  return actual->etype == expected;
}

static void type_text(int type, int ptr, int sid, char *out, size_t cap) {
  if (type == T_STRUCT) {
    StructDef *sd = sdef_get(sid);
    snprintf(out, cap, "struct %s%s", sd ? sd->tag : "?", ptr ? " *" : "");
  } else {
    snprintf(out, cap, "%s%s", type_name(type), ptr ? " *" : "");
  }
}

static int check_expr(Node *n);
static void check_stmt(Node *n);

static int numeric_result(int a, int b) {
  if (a == T_FLOAT || b == T_FLOAT) return T_FLOAT;
  if (a == T_ERR || b == T_ERR) return T_ERR;
  return T_INT;
}

static void tdesc(Node *n, char *buf, size_t cap) {
  if (n->etype == T_STRUCT) snprintf(buf, cap, "struct %s%s", n->tname ? n->tname : "?", n->ptr ? " *" : "");
  else snprintf(buf, cap, "%s%s", type_name(n->etype), n->ptr ? " *" : "");
}

static int is_lvalue(Node *n) {
  if (!n) return 0;
  if (n->kind == N_VAR || n->kind == N_INDEX || n->kind == N_MEMBER) return 1;
  if (n->kind == N_UN && n->sval && !strcmp(n->sval, "*")) return 1;
  return 0;
}

/* -------------------------------------------------------------- */
static int check_expr(Node *n) {
  if (!n) return T_VOID;
  char en[320], bn[420];

  switch (n->kind) {
    case N_NUM:  return n->etype = T_INT;
    case N_FNUM: return n->etype = T_FLOAT;
    case N_CHAR: return n->etype = T_CHAR;
    case N_STR:  return n->etype = T_STR;

    case N_VAR: {
      Sym *s = st_lookup(n->sval);
      if (!s) {
        snprintf(en, sizeof en, "Undeclared identifier '%s'", n->sval);
        snprintf(bn, sizeof bn, "'%s' ঘোষণা করা হয়নি", n->sval);
        err(n, en, bn);
        return n->etype = T_ERR;
      }
      n->sid = s->sid;
      n->ptr = s->ptr;
      n->is_arr = s->is_arr;
      n->arrsize = s->arrsize;
      if (s->type == T_STRUCT) {
        StructDef *sd = sdef_get(s->sid);
        if (sd && !n->tname) n->tname = strdup(sd->tag);
      }
      buf_printf(LOG, "line %-3d  use of '%s' resolved to %s %s (scope: %s)\n",
                 n->line, n->sval, type_name(s->type),
                 s->is_func ? "function" : s->is_arr ? "array" : s->ptr ? "pointer" : "variable",
                 s->scope_name);
      return n->etype = s->type;
    }

    case N_INDEX: {
      int bt;
      Node *base = n->kids[1];
      check_expr(n->kids[0]);
      if (base) {
        bt = check_expr(base);
        n->sid = base->sid;
        n->tname = base->tname ? strdup(base->tname) : NULL;
        if (!base->is_arr && !base->ptr && bt != T_ERR)
          warn(n, "Subscript applied to a non-array value",
                        "অ্যারে নয় এমন মানে index ব্যবহার করা হয়েছে");
        if (base->is_arr && n->kids[0]->kind == N_NUM &&
            (n->kids[0]->ival < 0 || n->kids[0]->ival >= base->arrsize)) {
          snprintf(en, sizeof en, "Index %ld is out of bounds (size %d)",
                   n->kids[0]->ival, base->arrsize);
          snprintf(bn, sizeof bn, "index %ld সীমার বাইরে (size %d)",
                   n->kids[0]->ival, base->arrsize);
          warn(n, en, bn);
        }
        return n->etype = bt;
      }
      Sym *s = st_lookup(n->sval);
      if (!s) {
        snprintf(en, sizeof en, "Undeclared array '%s'", n->sval);
        snprintf(bn, sizeof bn, "'%s' নামের অ্যারে ঘোষণা করা হয়নি", n->sval);
        err(n, en, bn);
        return n->etype = T_ERR;
      }
      n->sid = s->sid;
      if (n->kids[0]->kind == N_NUM && s->is_arr &&
          (n->kids[0]->ival < 0 || n->kids[0]->ival >= s->arrsize)) {
        snprintf(en, sizeof en, "Index %ld is out of bounds for '%s[%d]'",
                 n->kids[0]->ival, n->sval, s->arrsize);
        snprintf(bn, sizeof bn, "'%s[%d]' এর জন্য index %ld সীমার বাইরে",
                 n->sval, s->arrsize, n->kids[0]->ival);
        warn(n, en, bn);
      }
      return n->etype = s->type;
    }

    case N_MEMBER: {
      int bt = check_expr(n->kids[0]);
      Node *b = n->kids[0];
      if (bt == T_ERR) return n->etype = T_ERR;
      if (bt != T_STRUCT) {
        snprintf(en, sizeof en, "'%s%s' requires a struct on the left",
                 n->ival ? "->" : ".", n->sval);
        snprintf(bn, sizeof bn, "'%s%s' এর বাঁ পাশে struct থাকতে হবে",
                 n->ival ? "->" : ".", n->sval);
        err(n, en, bn);
        return n->etype = T_ERR;
      }
      if (n->ival && !b->ptr) {
        err(n, "'->' needs a pointer to a struct; use '.' instead",
                     "'->' এর জন্য struct pointer দরকার; এখানে '.' ব্যবহার করুন");
      } else if (!n->ival && b->ptr) {
        err(n, "'.' used on a struct pointer; use '->' instead",
                     "struct pointer এ '.' ব্যবহার হয়েছে; '->' ব্যবহার করুন");
      }
      Field *f = sdef_field(b->sid, n->sval);
      if (!f) {
        StructDef *sd = sdef_get(b->sid);
        snprintf(en, sizeof en, "struct %s has no member named '%s'",
                 sd ? sd->tag : "?", n->sval);
        snprintf(bn, sizeof bn, "struct %s এ '%s' নামে কোনো member নেই",
                 sd ? sd->tag : "?", n->sval);
        err(n, en, bn);
        return n->etype = T_ERR;
      }
      n->sid = f->sid;
      n->ptr = f->ptr;
      n->is_arr = f->is_arr;
      n->arrsize = f->arrsize;
      if (f->type == T_STRUCT) {
        StructDef *sd = sdef_get(f->sid);
        if (sd) n->tname = strdup(sd->tag);
      }
      buf_printf(LOG, "line %-3d  member '%s' of struct resolved to %s%s\n",
                 n->line, n->sval, type_name(f->type), f->is_arr ? "[]" : "");
      return n->etype = f->type;
    }

    case N_ASSIGN: {
      int lt = check_expr(n->kids[0]);
      int rt = check_expr(n->kids[1]);
      Node *l = n->kids[0], *r = n->kids[1];
      if (!is_lvalue(l)) {
        err(n, "Left side of '=' is not assignable",
                     "'=' এর বাঁ পাশে assign করা যায় এমন কিছু নেই");
        return n->etype = T_ERR;
      }
      if (lt == T_ERR || rt == T_ERR) return n->etype = T_ERR;
      n->sid = l->sid; n->ptr = l->ptr;
      if (l->ptr || r->ptr || lt == T_STRUCT || rt == T_STRUCT) return n->etype = lt;
      if (rt == T_STR && !(lt == T_CHAR && l->is_arr)) {
        snprintf(en, sizeof en, "Cannot assign a string to %s", type_name(lt));
        snprintf(bn, sizeof bn, "%s এ string assign করা যায় না", type_name(lt));
        err(n, en, bn);
      } else if (lt != rt && rt != T_STR) {
        snprintf(en, sizeof en, "Implicit conversion %s -> %s", type_name(rt), type_name(lt));
        snprintf(bn, sizeof bn, "স্বয়ংক্রিয় রূপান্তর %s -> %s", type_name(rt), type_name(lt));
        warn(n, en, bn);
        buf_printf(LOG, "line %-3d  implicit cast %s -> %s inserted\n",
                   n->line, type_name(rt), type_name(lt));
      }
      return n->etype = lt;
    }

    case N_BIN: {
      int a = check_expr(n->kids[0]);
      int b = check_expr(n->kids[1]);
      const char *op = n->sval;
      if (a == T_STR || b == T_STR) {
        snprintf(en, sizeof en, "Operator '%s' cannot be applied to a string", op);
        snprintf(bn, sizeof bn, "'%s' অপারেটর string এ ব্যবহার করা যায় না", op);
        err(n, en, bn);
        return n->etype = T_ERR;
      }
      if (a == T_STRUCT || b == T_STRUCT) {
        snprintf(en, sizeof en, "Operator '%s' cannot be applied to a whole struct", op);
        snprintf(bn, sizeof bn, "'%s' অপারেটর পুরো struct এ ব্যবহার করা যায় না", op);
        err(n, en, bn);
        return n->etype = T_ERR;
      }
      if (!strcmp(op, "%") && (a == T_FLOAT || b == T_FLOAT)) {
        err(n, "Operator '%' requires integer operands",
                     "'%' অপারেটরের জন্য পূর্ণসংখ্যা প্রয়োজন");
        return n->etype = T_ERR;
      }
      if (!strcmp(op, "<") || !strcmp(op, ">") || !strcmp(op, "<=") ||
          !strcmp(op, ">=") || !strcmp(op, "==") || !strcmp(op, "!=") ||
          !strcmp(op, "&&") || !strcmp(op, "||"))
        return n->etype = T_INT;
      if (n->kids[1] && n->kids[1]->kind == N_NUM && n->kids[1]->ival == 0 &&
          (!strcmp(op, "/") || !strcmp(op, "%")))
        err(n, "Division by zero", "শূন্য দিয়ে ভাগ করা হচ্ছে");
      return n->etype = numeric_result(a, b);
    }

    case N_UN: {
      int t = check_expr(n->kids[0]);
      Node *k = n->kids[0];
      if (!strcmp(n->sval, "!")) return n->etype = T_INT;
      if (!strcmp(n->sval, "&")) {
        if (!is_lvalue(k))
          err(n, "'&' needs a variable, not a temporary value",
                       "'&' এর জন্য ভেরিয়েবল দরকার");
        n->sid = k->sid;
        n->ptr = k->ptr + 1;
        if (k->tname) n->tname = strdup(k->tname);
        return n->etype = t;
      }
      if (!strcmp(n->sval, "*")) {
        if (!k->ptr)
          err(n, "'*' used on a value that is not a pointer",
                       "pointer নয় এমন মানে '*' ব্যবহার করা হয়েছে");
        n->sid = k->sid;
        n->ptr = k->ptr > 0 ? k->ptr - 1 : 0;
        if (k->tname) n->tname = strdup(k->tname);
        return n->etype = t;
      }
      if (!strcmp(n->sval, "++") || !strcmp(n->sval, "--")) {
        if (!is_lvalue(k))
          err(n, "'++' / '--' need a variable",
                       "'++' / '--' এর জন্য ভেরিয়েবল দরকার");
      }
      n->sid = k->sid;
      n->ptr = k->ptr;
      return n->etype = (t == T_ERR ? T_ERR : t);
    }

    case N_CALL: {
      int argc = 0;
      for (Node *a = n->kids[0]; a; a = a->next) { check_expr(a); argc++; }
      if (is_builtin(n->sval)) {
        if (argc == 0) {
          snprintf(en, sizeof en, "'%s' needs at least a format string", n->sval);
          snprintf(bn, sizeof bn, "'%s' এ অন্তত একটি format string দিতে হবে", n->sval);
          err(n, en, bn);
        } else if (n->kids[0]->kind != N_STR) {
          snprintf(en, sizeof en, "First argument of '%s' must be a string literal", n->sval);
          snprintf(bn, sizeof bn, "'%s' এর প্রথম argument string হতে হবে", n->sval);
          err(n, en, bn);
        }
        buf_printf(LOG, "line %-3d  built-in %s called with %d argument(s)\n",
                   n->line, n->sval, argc);
        return n->etype = T_INT;
      }
      Sym *f = st_lookup(n->sval);
      if (!f || !f->is_func) {
        snprintf(en, sizeof en, "Call to undefined function '%s'", n->sval);
        snprintf(bn, sizeof bn, "'%s' নামের কোনো ফাংশন নেই", n->sval);
        err(n, en, bn);
        return n->etype = T_ERR;
      }
      if (f->nparams != argc) {
        snprintf(en, sizeof en, "Function '%s' expects %d argument(s) but got %d",
                 n->sval, f->nparams, argc);
        snprintf(bn, sizeof bn, "'%s' ফাংশনে %d টি argument দরকার, দেওয়া হয়েছে %d",
                 n->sval, f->nparams, argc);
        err(n, en, bn);
      }
      int ai = 0;
      for (Node *a = n->kids[0]; a && ai < f->nparams; a = a->next, ai++) {
        if (!compatible(f->param_type[ai], f->param_ptr[ai], f->param_sid[ai], a)) {
          char expected[96], actual[96];
          type_text(f->param_type[ai], f->param_ptr[ai], f->param_sid[ai], expected, sizeof expected);
          type_text(a->etype, a->ptr || a->is_arr, a->sid, actual, sizeof actual);
          snprintf(en, sizeof en, "Function '%s' argument %d expects %s but got %s",
                   n->sval, ai + 1, expected, actual);
          snprintf(bn, sizeof bn, "Function '%s' argument %d এ %s দরকার, %s দেওয়া হয়েছে",
                   n->sval, ai + 1, expected, actual);
          err(a, en, bn);
        }
      }
      n->sid = f->sid;
      n->ptr = f->ptr;
      buf_printf(LOG, "line %-3d  call '%s' -> %s\n", n->line, n->sval, type_name(f->type));
      return n->etype = f->type;
    }
    default: return T_VOID;
  }
}

/* -------------------------------------------------------------- */
static void resolve_struct_tag(Node *d) {
  char en[256], bn[320];
  if (d->dtype != T_STRUCT) { d->sid = -1; return; }
  d->sid = sdef_find(d->tname);
  if (d->sid < 0) {
    snprintf(en, sizeof en, "Unknown struct type 'struct %s'", d->tname ? d->tname : "?");
    snprintf(bn, sizeof bn, "'struct %s' নামের কোনো type নেই", d->tname ? d->tname : "?");
    err(d, en, bn);
  }
}

static void declare_var(Node *d) {
  char en[256], bn[320];
  resolve_struct_tag(d);
  if (st_lookup_current(d->sval)) {
    snprintf(en, sizeof en, "Redeclaration of '%s'", d->sval);
    snprintf(bn, sizeof bn, "'%s' আগেই ঘোষণা করা হয়েছে", d->sval);
    err(d, en, bn);
    return;
  }
  Sym *s = st_declare(d->sval, d->dtype, d->line);
  s->is_arr = d->is_arr;
  s->arrsize = d->arrsize;
  s->ptr = d->ptr;
  s->sid = d->sid;
  buf_printf(LOG, "line %-3d  declare %s%s %s%s in scope '%s'\n",
             d->line,
             d->dtype == T_STRUCT ? "struct " : "",
             d->dtype == T_STRUCT ? (d->tname ? d->tname : "?") : type_name(d->dtype),
             d->ptr ? "*" : "", d->sval, s->scope_name);
  if (d->kids[0]) {
    int rt = check_expr(d->kids[0]);
    if (rt != T_ERR && rt != d->dtype && rt != T_VOID && !d->ptr &&
        d->dtype != T_STRUCT && rt != T_STR) {
      snprintf(en, sizeof en, "Initialising %s '%s' with %s", type_name(d->dtype), d->sval, type_name(rt));
      snprintf(bn, sizeof bn, "%s '%s' কে %s দিয়ে initialise করা হচ্ছে", type_name(d->dtype), d->sval, type_name(rt));
      warn(d, en, bn);
    }
  }
}

static void register_struct(Node *sd) {
  char en[256], bn[320];
  int id = sdef_add(sd->sval, sd->line);
  if (id < 0) {
    snprintf(en, sizeof en, "Redefinition of 'struct %s'", sd->sval);
    snprintf(bn, sizeof bn, "'struct %s' একাধিকবার সংজ্ঞায়িত", sd->sval);
    err(sd, en, bn);
    return;
  }
  sd->sid = id;
  int nf = 0;
  for (Node *f = sd->kids[0]; f; f = f->next) {
    int fsid = -1;
    if (f->dtype == T_STRUCT) {
      fsid = sdef_find(f->tname);
      if (fsid < 0 && !f->ptr) {
        snprintf(en, sizeof en, "Unknown struct type 'struct %s' in field '%s'",
                 f->tname ? f->tname : "?", f->sval);
        snprintf(bn, sizeof bn, "'%s' field এ অজানা type 'struct %s'",
                 f->sval, f->tname ? f->tname : "?");
        err(f, en, bn);
      }
    }
    f->sid = fsid;
    if (sdef_field(id, f->sval)) {
      snprintf(en, sizeof en, "Duplicate member '%s' in struct %s", f->sval, sd->sval);
      snprintf(bn, sizeof bn, "struct %s এ '%s' member একাধিকবার আছে", sd->sval, f->sval);
      err(f, en, bn);
      continue;
    }
    sdef_add_field(id, f->sval, f->dtype, fsid, f->ptr, f->is_arr, f->arrsize);
    nf++;
  }
  StructDef *S = sdef_get(id);
  buf_printf(LOG, "line %-3d  declare struct %s with %d member(s), %d slot(s)\n",
             sd->line, sd->sval, nf, S ? S->slots : 0);
}

static void check_stmt(Node *n) {
  for (; n; n = n->next) {
    switch (n->kind) {
      case N_VARDECL: declare_var(n); break;
      case N_BLOCK:   st_push("block"); check_stmt(n->kids[0]); st_pop(); break;
      case N_EXPRSTMT: check_expr(n->kids[0]); break;
      case N_IF:
        check_expr(n->kids[0]);
        check_stmt(n->kids[1]);
        check_stmt(n->kids[2]);
        break;
      case N_WHILE:
        check_expr(n->kids[0]); loop_depth++; check_stmt(n->kids[1]); loop_depth--; break;
      case N_FOR:
        st_push("for");
        if (n->kids[0] && n->kids[0]->kind == N_VARDECL) check_stmt(n->kids[0]);
        else check_expr(n->kids[0]);
        check_expr(n->kids[1]); check_expr(n->kids[2]);
        loop_depth++; check_stmt(n->kids[3]); loop_depth--;
        st_pop();
        break;
      case N_RETURN: {
        int t = n->kids[0] ? check_expr(n->kids[0]) : T_VOID;
        if (cur_ret_type == T_VOID && t != T_VOID)
          err(n, "Returning a value from a void function",
                 "void ফাংশন থেকে মান ফেরত দেওয়া হচ্ছে");
        else if (cur_ret_type != T_VOID && t == T_VOID)
          err(n, "Missing return value", "return এ মান দেওয়া হয়নি");
        else if (t != T_VOID && !compatible(cur_ret_type, cur_ret_ptr, cur_ret_sid, n->kids[0])) {
          char expected[96], actual[96], en[256], bn[320];
          type_text(cur_ret_type, cur_ret_ptr, cur_ret_sid, expected, sizeof expected);
          type_text(t, n->kids[0]->ptr || n->kids[0]->is_arr, n->kids[0]->sid, actual, sizeof actual);
          snprintf(en, sizeof en, "Incompatible return type: expected %s but got %s", expected, actual);
          snprintf(bn, sizeof bn, "Return type সঠিক নয়: %s দরকার, %s দেওয়া হয়েছে", expected, actual);
          err(n, en, bn);
        }
        break;
      }
      case N_BREAK:
        if (!loop_depth) err(n, "'break' used outside a loop",
                                      "লুপের বাইরে 'break' ব্যবহার করা হয়েছে");
        break;
      case N_CONTINUE:
        if (!loop_depth) err(n, "'continue' used outside a loop",
                                      "লুপের বাইরে 'continue' ব্যবহার করা হয়েছে");
        break;
      default: break;
    }
  }
}

void semantic_analyse(Node *root, Buf *log) {
  LOG = log;
  loop_depth = 0;
  if (!root) return;

  /* pass 0 — struct types */
  for (Node *e = root->kids[0]; e; e = e->next)
    if (e->kind == N_STRUCTDEF) register_struct(e);

  /* pass 1 — hoist functions so they may call each other in any order */
  for (Node *e = root->kids[0]; e; e = e->next) {
    if (e->kind == N_FUNC) {
      if (st_lookup_current(e->sval)) {
        char en[256], bn[320];
        snprintf(en, sizeof en, "Redefinition of function '%s'", e->sval);
        snprintf(bn, sizeof bn, "'%s' ফাংশন একাধিকবার সংজ্ঞায়িত", e->sval);
        err(e, en, bn);
        continue;
      }
      Sym *s = st_declare(e->sval, e->dtype, e->line);
      s->is_func = 1;
      s->ptr = e->ptr;
      s->sid = e->dtype == T_STRUCT ? sdef_find(e->tname) : -1;
      for (Node *p = e->kids[0]; p; p = p->next) {
        resolve_struct_tag(p);
        if (s->nparams < BHASHAC_MAX_PARAMS) {
          int i = s->nparams++;
          s->param_type[i] = p->dtype;
          s->param_ptr[i] = p->ptr || p->is_arr;
          s->param_sid[i] = p->sid;
          s->param_is_arr[i] = p->is_arr;
        } else {
          err(p, "Too many function parameters (maximum 32)",
                 "Function parameter খুব বেশি (সর্বোচ্চ 32)");
        }
      }
      buf_printf(log, "line %-3d  declare function %s %s(%d param)\n",
                 e->line, type_name(e->dtype), e->sval, s->nparams);
    }
  }

  int has_main = 0;
  /* pass 2 — bodies */
  for (Node *e = root->kids[0]; e; e = e->next) {
    if (e->kind == N_VARDECL) { declare_var(e); continue; }
    if (e->kind != N_FUNC) continue;
    if (!strcmp(e->sval, "main") || !strcmp(e->sval, "প্রধান")) has_main = 1;
    cur_ret_type = e->dtype;
    cur_ret_ptr = e->ptr;
    cur_ret_sid = e->dtype == T_STRUCT ? sdef_find(e->tname) : -1;
    st_push(e->sval);
    for (Node *p = e->kids[0]; p; p = p->next) {
      resolve_struct_tag(p);
      Sym *ps = st_declare(p->sval, p->dtype, p->line);
      ps->ptr = p->ptr;
      ps->sid = p->sid;
      ps->is_arr = p->is_arr;
      ps->arrsize = p->arrsize;
      buf_printf(log, "line %-3d  parameter %s%s %s of '%s'\n",
                 p->line, type_name(p->dtype), p->ptr ? " *" : "", p->sval, e->sval);
    }
    check_stmt(e->kids[1]->kids[0]);
    st_pop();
  }

  if (!has_main)
    err(root, "No 'main' function found", "কোনো 'main' ফাংশন পাওয়া যায়নি");

  buf_printf(log, "\nsemantic analysis finished with %d error(s)\n", diag_error_count());
  (void)tdesc;
}
