%{
/* ============================================================
 *  parser.y  —  PHASE 2 : Syntax Analysis  (bison, LALR(1))
 *  Builds the abstract syntax tree consumed by phases 3-6.
 * ============================================================ */
#include "ast.h"
#include "tokens.h"

int  yylex(void);
extern int yylineno;
extern int yylloc_line, yylloc_col;
void yyerror(const char *s);

Node *g_ast = NULL;

/* copy the type carried by a type specifier onto a declarator */
static void apply_type(Node *list, Node *ts) {
  for (Node *p = list; p; p = p->next) {
    p->dtype = ts->dtype;
    p->sid   = ts->sid;
    if (ts->sval && *ts->sval) p->tname = strdup(ts->sval);
  }
}
%}

%locations
%define parse.error detailed

%union {
  long          ival;
  double        fval;
  char         *sval;
  struct Node  *node;
  int           itype;
}

%token KW_INT KW_FLOAT KW_CHAR KW_VOID KW_STRUCT
%token KW_IF KW_ELSE KW_WHILE KW_FOR KW_RETURN KW_BREAK KW_CONTINUE
%token <sval> IDENT STRING_LIT
%token <ival> INT_LIT CHAR_LIT
%token <fval> FLOAT_LIT
%token EQ NE LE GE AND OR INC DEC ARROW
%destructor { free($$); } <sval>

%type <node> program ext_list ext_decl func_def param_list param
%type <node> block stmt_list stmt var_decl init_list init_decl struct_def
%type <node> field_list field type_spec
%type <node> expr expr_opt arg_list primary postfix unary
%type <itype> ptr_opt

%right '='
%left OR
%left AND
%left EQ NE
%left '<' '>' LE GE
%left '+' '-'
%left '*' '/' '%'
%precedence '!' UMINUS
%precedence NO_ELSE
%precedence KW_ELSE

%start program
%%

program
  : ext_list                       { g_ast = nd_at(N_PROGRAM, 1, 1); g_ast->kids[0] = $1; $$ = g_ast; }
  ;

ext_list
  : ext_decl                       { $$ = $1; }
  | ext_list ext_decl              { $$ = nd_append($1, $2); }
  ;

ext_decl
  : func_def                       { $$ = $1; }
  | var_decl ';'                   { $$ = $1; }
  | struct_def ';'                 { $$ = $1; }
  | error ';'                      { yyerrok; $$ = nd_at(N_EMPTY, @1.first_line, @1.first_column); }
  ;

struct_def
  : KW_STRUCT IDENT '{' field_list '}'
      { $$ = nd_take_at(N_STRUCTDEF, @$.first_line, @$.first_column, $2); $$->kids[0] = $4; }
  ;

field_list
  : field                          { $$ = $1; }
  | field_list field               { $$ = nd_append($1, $2); }
  ;

field
  : type_spec init_list ';'
      { apply_type($2, $1);
        for (Node *p = $2; p; p = p->next) p->kind = N_FIELD;
        $$ = $2; ast_free($1); }
  ;

type_spec
  : KW_INT                         { $$ = nd_at(N_EMPTY, @$.first_line, @$.first_column); $$->dtype = T_INT; }
  | KW_FLOAT                       { $$ = nd_at(N_EMPTY, @$.first_line, @$.first_column); $$->dtype = T_FLOAT; }
  | KW_CHAR                        { $$ = nd_at(N_EMPTY, @$.first_line, @$.first_column); $$->dtype = T_CHAR; }
  | KW_VOID                        { $$ = nd_at(N_EMPTY, @$.first_line, @$.first_column); $$->dtype = T_VOID; }
  | KW_STRUCT IDENT                { $$ = nd_take_at(N_EMPTY, @$.first_line, @$.first_column, $2); $$->dtype = T_STRUCT; }
  ;

ptr_opt
  : %empty                         { $$ = 0; }
  | '*'                            { $$ = 1; }
  ;

func_def
  : type_spec ptr_opt IDENT '(' param_list ')' block
      { $$ = nd_take_at(N_FUNC, @$.first_line, @$.first_column, $3); $$->dtype = $1->dtype;
        $$->ptr = $2;
        if ($1->sval && *$1->sval) $$->tname = strdup($1->sval);
        $$->kids[0] = $5; $$->kids[1] = $7; ast_free($1); }
  ;

param_list
  : %empty                         { $$ = NULL; }
  | KW_VOID                        { $$ = NULL; }
  | param                          { $$ = $1; }
  | param_list ',' param           { $$ = nd_append($1, $3); }
  ;

param
  : type_spec ptr_opt IDENT
      { $$ = nd_take_at(N_PARAM, @$.first_line, @$.first_column, $3); $$->dtype = $1->dtype; $$->ptr = $2;
        if ($1->sval && *$1->sval) $$->tname = strdup($1->sval); ast_free($1); }
  | type_spec ptr_opt IDENT '[' ']'
      { $$ = nd_take_at(N_PARAM, @$.first_line, @$.first_column, $3); $$->dtype = $1->dtype; $$->ptr = 1;
        $$->is_arr = 1;
        if ($1->sval && *$1->sval) $$->tname = strdup($1->sval); ast_free($1); }
  ;

block
  : '{' stmt_list '}'              { $$ = nd_at(N_BLOCK, @$.first_line, @$.first_column); $$->kids[0] = $2; }
  | '{' '}'                        { $$ = nd_at(N_BLOCK, @$.first_line, @$.first_column); }
  ;

stmt_list
  : stmt                           { $$ = $1; }
  | stmt_list stmt                 { $$ = nd_append($1, $2); }
  ;

var_decl
  : type_spec init_list            { apply_type($2, $1); $$ = $2; ast_free($1); }
  ;

init_list
  : init_decl                      { $$ = $1; }
  | init_list ',' init_decl        { $$ = nd_append($1, $3); }
  ;

init_decl
  : ptr_opt IDENT                  { $$ = nd_take_at(N_VARDECL, @$.first_line, @$.first_column, $2); $$->ptr = $1; }
  | ptr_opt IDENT '=' expr         { $$ = nd_take_at(N_VARDECL, @$.first_line, @$.first_column, $2); $$->ptr = $1;
                                     $$->kids[0] = $4; }
  | ptr_opt IDENT '[' INT_LIT ']'  { $$ = nd_take_at(N_VARDECL, @$.first_line, @$.first_column, $2); $$->ptr = $1;
                                     $$->is_arr = 1; $$->arrsize = (int)$4; }
  ;

stmt
  : var_decl ';'                   { $$ = $1; }
  | expr ';'                       { $$ = nd_at(N_EXPRSTMT, @$.first_line, @$.first_column); $$->kids[0] = $1; }
  | ';'                            { $$ = nd_at(N_EMPTY, @$.first_line, @$.first_column); }
  | block                          { $$ = $1; }
  | KW_IF '(' expr ')' stmt %prec NO_ELSE
                                   { $$ = nd_at(N_IF, @$.first_line, @$.first_column); $$->kids[0] = $3; $$->kids[1] = $5; }
  | KW_IF '(' expr ')' stmt KW_ELSE stmt
                                   { $$ = nd_at(N_IF, @$.first_line, @$.first_column); $$->kids[0] = $3;
                                     $$->kids[1] = $5; $$->kids[2] = $7; }
  | KW_WHILE '(' expr ')' stmt     { $$ = nd_at(N_WHILE, @$.first_line, @$.first_column); $$->kids[0] = $3; $$->kids[1] = $5; }
  | KW_FOR '(' var_decl ';' expr_opt ';' expr_opt ')' stmt
                                   { $$ = nd_at(N_FOR, @$.first_line, @$.first_column); $$->kids[0] = $3; $$->kids[1] = $5;
                                     $$->kids[2] = $7; $$->kids[3] = $9; }
  | KW_FOR '(' expr_opt ';' expr_opt ';' expr_opt ')' stmt
                                   { $$ = nd_at(N_FOR, @$.first_line, @$.first_column); $$->kids[0] = $3; $$->kids[1] = $5;
                                     $$->kids[2] = $7; $$->kids[3] = $9; }
  | KW_RETURN expr ';'             { $$ = nd_at(N_RETURN, @$.first_line, @$.first_column); $$->kids[0] = $2; }
  | KW_RETURN ';'                  { $$ = nd_at(N_RETURN, @$.first_line, @$.first_column); }
  | KW_BREAK ';'                   { $$ = nd_at(N_BREAK, @$.first_line, @$.first_column); }
  | KW_CONTINUE ';'                { $$ = nd_at(N_CONTINUE, @$.first_line, @$.first_column); }
  | error ';'                      { yyerrok; $$ = nd_at(N_EMPTY, @1.first_line, @1.first_column); }
  ;

expr_opt
  : %empty                         { $$ = NULL; }
  | expr                           { $$ = $1; }
  ;

expr
  : expr '=' expr                  { $$ = nd_str_at(N_ASSIGN, @$.first_line, @$.first_column, "=");
                                     $$->kids[0] = $1; $$->kids[1] = $3; }
  | expr '+' expr                  { $$ = nd_str_at(N_BIN, @$.first_line, @$.first_column, "+");  $$->kids[0]=$1; $$->kids[1]=$3; }
  | expr '-' expr                  { $$ = nd_str_at(N_BIN, @$.first_line, @$.first_column, "-");  $$->kids[0]=$1; $$->kids[1]=$3; }
  | expr '*' expr                  { $$ = nd_str_at(N_BIN, @$.first_line, @$.first_column, "*");  $$->kids[0]=$1; $$->kids[1]=$3; }
  | expr '/' expr                  { $$ = nd_str_at(N_BIN, @$.first_line, @$.first_column, "/");  $$->kids[0]=$1; $$->kids[1]=$3; }
  | expr '%' expr                  { $$ = nd_str_at(N_BIN, @$.first_line, @$.first_column, "%");  $$->kids[0]=$1; $$->kids[1]=$3; }
  | expr '<' expr                  { $$ = nd_str_at(N_BIN, @$.first_line, @$.first_column, "<");  $$->kids[0]=$1; $$->kids[1]=$3; }
  | expr '>' expr                  { $$ = nd_str_at(N_BIN, @$.first_line, @$.first_column, ">");  $$->kids[0]=$1; $$->kids[1]=$3; }
  | expr LE expr                   { $$ = nd_str_at(N_BIN, @$.first_line, @$.first_column, "<="); $$->kids[0]=$1; $$->kids[1]=$3; }
  | expr GE expr                   { $$ = nd_str_at(N_BIN, @$.first_line, @$.first_column, ">="); $$->kids[0]=$1; $$->kids[1]=$3; }
  | expr EQ expr                   { $$ = nd_str_at(N_BIN, @$.first_line, @$.first_column, "=="); $$->kids[0]=$1; $$->kids[1]=$3; }
  | expr NE expr                   { $$ = nd_str_at(N_BIN, @$.first_line, @$.first_column, "!="); $$->kids[0]=$1; $$->kids[1]=$3; }
  | expr AND expr                  { $$ = nd_str_at(N_BIN, @$.first_line, @$.first_column, "&&"); $$->kids[0]=$1; $$->kids[1]=$3; }
  | expr OR expr                   { $$ = nd_str_at(N_BIN, @$.first_line, @$.first_column, "||"); $$->kids[0]=$1; $$->kids[1]=$3; }
  | '-' expr %prec UMINUS          { $$ = nd_str_at(N_UN, @$.first_line, @$.first_column, "-"); $$->kids[0] = $2; }
  | '!' expr                       { $$ = nd_str_at(N_UN, @$.first_line, @$.first_column, "!"); $$->kids[0] = $2; }
  | '&' expr %prec UMINUS          { $$ = nd_str_at(N_UN, @$.first_line, @$.first_column, "&"); $$->kids[0] = $2; }
  | '*' expr %prec UMINUS          { $$ = nd_str_at(N_UN, @$.first_line, @$.first_column, "*"); $$->kids[0] = $2; }
  | unary                          { $$ = $1; }
  ;

unary
  : postfix                        { $$ = $1; }
  | postfix INC                    { $$ = nd_str_at(N_UN, @$.first_line, @$.first_column, "++"); $$->kids[0] = $1; }
  | postfix DEC                    { $$ = nd_str_at(N_UN, @$.first_line, @$.first_column, "--"); $$->kids[0] = $1; }
  ;

postfix
  : primary                        { $$ = $1; }
  | postfix '[' expr ']'
      { $$ = nd_str_at(N_INDEX, @$.first_line, @$.first_column,
                       $1->kind == N_VAR ? $1->sval : "");
        $$->kids[0] = $3; $$->kids[1] = $1; }
  | postfix '.' IDENT
      { $$ = nd_take_at(N_MEMBER, @$.first_line, @$.first_column, $3); $$->kids[0] = $1; $$->ival = 0; }
  | postfix ARROW IDENT
      { $$ = nd_take_at(N_MEMBER, @$.first_line, @$.first_column, $3); $$->kids[0] = $1; $$->ival = 1; }
  ;

primary
  : INT_LIT                        { $$ = nd_at(N_NUM, @$.first_line, @$.first_column);  $$->ival = $1; }
  | FLOAT_LIT                      { $$ = nd_at(N_FNUM, @$.first_line, @$.first_column); $$->fval = $1; }
  | CHAR_LIT                       { $$ = nd_at(N_CHAR, @$.first_line, @$.first_column); $$->ival = $1; }
  | STRING_LIT                     { $$ = nd_take_at(N_STR, @$.first_line, @$.first_column, $1); }
  | IDENT                          { $$ = nd_take_at(N_VAR, @$.first_line, @$.first_column, $1); }
  | IDENT '(' arg_list ')'         { $$ = nd_take_at(N_CALL, @$.first_line, @$.first_column, $1); $$->kids[0] = $3; }
  | '(' expr ')'                   { $$ = $2; }
  ;

arg_list
  : %empty                         { $$ = NULL; }
  | expr                           { $$ = $1; }
  | arg_list ',' expr              { $$ = nd_append($1, $3); }
  ;

%%

void yyerror(const char *s) {
  char en[256], bn[320];
  snprintf(en, sizeof en, "Syntax error: %s", s);
  snprintf(bn, sizeof bn, "সিনট্যাক্স ত্রুটি: %s", s);
  diag_add("syntax", "error", yylloc_line, yylloc_col, en, bn);
}
