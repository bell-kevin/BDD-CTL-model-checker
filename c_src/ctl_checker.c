#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_LABEL_LEN 64
#define MAX_FORMULA_LEN 512

// -------------------- data structures --------------------
typedef struct {
    int from;
    int to;
} Transition;

typedef struct {
    int num_states;
    int num_transitions;
    Transition *transitions;
    char ***labeling;        // labeling[state][label_index]
    int *label_counts;       // number of labels per state
    int init_count;
    int *init_states;
} TransitionSystem;

typedef struct {
    int size;
    unsigned char *data; // 0/1 membership
} StateSet;

typedef enum {
    NODE_ATOM,
    NODE_NOT,
    NODE_AND,
    NODE_OR,
    NODE_EX,
    NODE_AX,
    NODE_EF,
    NODE_AF,
    NODE_EG,
    NODE_AG,
    NODE_EU,
    NODE_AU
} NodeType;

typedef struct Node {
    NodeType type;
    char *atom;
    struct Node *left;
    struct Node *right;
} Node;

// -------------------- error helper --------------------
static _Noreturn void fail(const char *format, ...) {
    va_list args;
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fputc('\n', stderr);
    exit(EXIT_FAILURE);
}

// -------------------- memory helpers --------------------
static void *checked_calloc(size_t count, size_t size) {
    void *ptr = calloc(count, size);
    if (!ptr) {
        fprintf(stderr, "Out of memory\n");
        exit(EXIT_FAILURE);
    }
    return ptr;
}

static char *checked_strdup(const char *src) {
    char *copy = strdup(src);
    if (!copy) {
        fprintf(stderr, "Out of memory\n");
        exit(EXIT_FAILURE);
    }
    return copy;
}

// -------------------- set operations --------------------
static StateSet set_create(int size) {
    StateSet s;
    s.size = size;
    s.data = (unsigned char *)checked_calloc(size, sizeof(unsigned char));
    return s;
}

static void set_free(StateSet *s) {
    free(s->data);
    s->data = NULL;
    s->size = 0;
}

static bool set_equal(const StateSet *a, const StateSet *b) {
    if (a->size != b->size) return false;
    return memcmp(a->data, b->data, a->size) == 0;
}

static StateSet set_union(const StateSet *a, const StateSet *b) {
    StateSet res = set_create(a->size);
    for (int i = 0; i < a->size; i++) {
        res.data[i] = (unsigned char)((a->data[i] || b->data[i]) ? 1 : 0);
    }
    return res;
}

static StateSet set_intersection(const StateSet *a, const StateSet *b) {
    StateSet res = set_create(a->size);
    for (int i = 0; i < a->size; i++) {
        res.data[i] = (unsigned char)((a->data[i] && b->data[i]) ? 1 : 0);
    }
    return res;
}

static StateSet set_complement(const StateSet *a) {
    StateSet res = set_create(a->size);
    for (int i = 0; i < a->size; i++) {
        res.data[i] = (unsigned char)(a->data[i] ? 0 : 1);
    }
    return res;
}

// -------------------- transition system helpers --------------------
static int has_label(const TransitionSystem *ts, int state, const char *label) {
    for (int i = 0; i < ts->label_counts[state]; i++) {
        if (strcmp(ts->labeling[state][i], label) == 0) {
            return 1;
        }
    }
    return 0;
}

static StateSet pre(const TransitionSystem *ts, const StateSet *X) {
    StateSet res = set_create(ts->num_states);
    for (int i = 0; i < ts->num_transitions; i++) {
        int u = ts->transitions[i].from;
        int v = ts->transitions[i].to;
        if (X->data[v]) {
            res.data[u] = 1;
        }
    }
    return res;
}

// -------------------- parser --------------------
typedef enum {
    TOK_EOF,
    TOK_IDENTIFIER,
    TOK_NOT,
    TOK_AND,
    TOK_OR,
    TOK_EX,
    TOK_AX,
    TOK_EF,
    TOK_AF,
    TOK_EG,
    TOK_AG,
    TOK_E,
    TOK_A,
    TOK_U,
    TOK_LPAREN,
    TOK_RPAREN,
    TOK_LBRACKET,
    TOK_RBRACKET
} TokenType;

typedef struct {
    TokenType type;
    char lexeme[MAX_LABEL_LEN];
} Token;

typedef struct {
    Token *tokens;
    int count;
    int pos;
} TokenStream;

static int is_identifier_char(char c) {
    return isalnum((unsigned char)c) || c == '_';
}

// Bytes in the character at p, so that an error can show a symbol like an arrow whole.
static int character_length(const char *p) {
    int length = 1;
    while (((unsigned char)p[length] & 0xC0) == 0x80) length++;
    return length;
}

static TokenStream tokenize(const char *input) {
    TokenStream stream;
    stream.tokens = (Token *)checked_calloc(strlen(input) + 2, sizeof(Token));
    stream.count = 0;
    stream.pos = 0;

    const char *p = input;
    while (*p) {
        if (isspace((unsigned char)*p)) {
            p++;
            continue;
        }
        if (*p == '(') {
            stream.tokens[stream.count++] = (Token){TOK_LPAREN, "("};
            p++;
            continue;
        }
        if (*p == ')') {
            stream.tokens[stream.count++] = (Token){TOK_RPAREN, ")"};
            p++;
            continue;
        }
        if (*p == '[') {
            stream.tokens[stream.count++] = (Token){TOK_LBRACKET, "["};
            p++;
            continue;
        }
        if (*p == ']') {
            stream.tokens[stream.count++] = (Token){TOK_RBRACKET, "]"};
            p++;
            continue;
        }

        if (is_identifier_char(*p)) {
            char buf[MAX_LABEL_LEN];
            int idx = 0;
            while (*p && is_identifier_char(*p) && idx < MAX_LABEL_LEN - 1) {
                buf[idx++] = (char)*p;
                p++;
            }
            buf[idx] = '\0';
            if (is_identifier_char(*p)) {
                fail("Labels can have at most %d characters: %s...", MAX_LABEL_LEN - 1, buf);
            }
            Token tok;
            tok.type = TOK_IDENTIFIER;
            strncpy(tok.lexeme, buf, MAX_LABEL_LEN);

            if (strcmp(buf, "NOT") == 0) tok.type = TOK_NOT;
            else if (strcmp(buf, "AND") == 0) tok.type = TOK_AND;
            else if (strcmp(buf, "OR") == 0) tok.type = TOK_OR;
            else if (strcmp(buf, "EX") == 0) tok.type = TOK_EX;
            else if (strcmp(buf, "AX") == 0) tok.type = TOK_AX;
            else if (strcmp(buf, "EF") == 0) tok.type = TOK_EF;
            else if (strcmp(buf, "AF") == 0) tok.type = TOK_AF;
            else if (strcmp(buf, "EG") == 0) tok.type = TOK_EG;
            else if (strcmp(buf, "AG") == 0) tok.type = TOK_AG;
            else if (strcmp(buf, "E") == 0) tok.type = TOK_E;
            else if (strcmp(buf, "A") == 0) tok.type = TOK_A;
            else if (strcmp(buf, "U") == 0) tok.type = TOK_U;

            stream.tokens[stream.count++] = tok;
            continue;
        }

        fail("Unexpected character in formula: %.*s", character_length(p), p);
    }
    stream.tokens[stream.count++] = (Token){TOK_EOF, ""};
    return stream;
}

static Token current_token(TokenStream *stream) {
    return stream->tokens[stream->pos];
}

static Token advance(TokenStream *stream) {
    return stream->tokens[stream->pos++];
}

static void expect(TokenStream *stream, TokenType type, const char *message) {
    if (current_token(stream).type != type) {
        fprintf(stderr, "Parse error: %s\n", message);
        exit(EXIT_FAILURE);
    }
    advance(stream);
}

static Node *parse_expr(TokenStream *stream);

static Node *make_node(NodeType type, Node *left, Node *right, const char *atom) {
    Node *node = (Node *)checked_calloc(1, sizeof(Node));
    node->type = type;
    node->left = left;
    node->right = right;
    if (atom) node->atom = checked_strdup(atom);
    return node;
}

static Node *parse_unary(TokenStream *stream);

static Node *parse_paren(TokenStream *stream) {
    expect(stream, TOK_LPAREN, "Expected '('");
    Node *node = parse_expr(stream);
    expect(stream, TOK_RPAREN, "Expected ')'");
    return node;
}

static Node *parse_until(TokenStream *stream, bool universal) {
    advance(stream); // consume E or A
    expect(stream, TOK_LBRACKET, "Expected '[' after path quantifier");
    Node *left = parse_expr(stream);
    expect(stream, TOK_U, "Expected 'U' in until expression");
    Node *right = parse_expr(stream);
    expect(stream, TOK_RBRACKET, "Expected ']' after until expression");
    return make_node(universal ? NODE_AU : NODE_EU, left, right, NULL);
}

static Node *parse_unary(TokenStream *stream) {
    Token tok = current_token(stream);
    switch (tok.type) {
        case TOK_NOT:
            advance(stream);
            return make_node(NODE_NOT, parse_unary(stream), NULL, NULL);
        case TOK_EX:
            advance(stream);
            return make_node(NODE_EX, parse_unary(stream), NULL, NULL);
        case TOK_AX:
            advance(stream);
            return make_node(NODE_AX, parse_unary(stream), NULL, NULL);
        case TOK_EF:
            advance(stream);
            return make_node(NODE_EF, parse_unary(stream), NULL, NULL);
        case TOK_AF:
            advance(stream);
            return make_node(NODE_AF, parse_unary(stream), NULL, NULL);
        case TOK_EG:
            advance(stream);
            return make_node(NODE_EG, parse_unary(stream), NULL, NULL);
        case TOK_AG:
            advance(stream);
            return make_node(NODE_AG, parse_unary(stream), NULL, NULL);
        case TOK_E:
            return parse_until(stream, false);
        case TOK_A:
            return parse_until(stream, true);
        case TOK_LPAREN:
            return parse_paren(stream);
        case TOK_IDENTIFIER: {
            advance(stream);
            return make_node(NODE_ATOM, NULL, NULL, tok.lexeme);
        }
        case TOK_EOF:
            fail("The formula ends too early");
        default:
            fail("Unexpected '%s' in formula", tok.lexeme);
    }
}

static Node *parse_and(TokenStream *stream) {
    Node *node = parse_unary(stream);
    while (current_token(stream).type == TOK_AND) {
        advance(stream);
        node = make_node(NODE_AND, node, parse_unary(stream), NULL);
    }
    return node;
}

static Node *parse_or(TokenStream *stream) {
    Node *node = parse_and(stream);
    while (current_token(stream).type == TOK_OR) {
        advance(stream);
        node = make_node(NODE_OR, node, parse_and(stream), NULL);
    }
    return node;
}

static Node *parse_expr(TokenStream *stream) {
    return parse_or(stream);
}

static Node *parse_ctl(const char *input) {
    TokenStream stream = tokenize(input);
    Node *root = parse_expr(&stream);
    if (current_token(&stream).type != TOK_EOF) {
        fail("Unexpected '%s' after the end of the formula", current_token(&stream).lexeme);
    }
    free(stream.tokens);
    return root;
}

static void free_ast(Node *node) {
    if (!node) return;
    free_ast(node->left);
    free_ast(node->right);
    free(node->atom);
    free(node);
}

// -------------------- CTL evaluation --------------------
static StateSet eval(const TransitionSystem *ts, Node *node) {
    switch (node->type) {
        case NODE_ATOM: {
            StateSet res = set_create(ts->num_states);
            for (int s = 0; s < ts->num_states; s++) {
                if (has_label(ts, s, node->atom)) res.data[s] = 1;
            }
            return res;
        }
        case NODE_NOT: {
            StateSet child = eval(ts, node->left);
            StateSet res = set_complement(&child);
            set_free(&child);
            return res;
        }
        case NODE_AND: {
            StateSet left = eval(ts, node->left);
            StateSet right = eval(ts, node->right);
            StateSet res = set_intersection(&left, &right);
            set_free(&left);
            set_free(&right);
            return res;
        }
        case NODE_OR: {
            StateSet left = eval(ts, node->left);
            StateSet right = eval(ts, node->right);
            StateSet res = set_union(&left, &right);
            set_free(&left);
            set_free(&right);
            return res;
        }
        case NODE_EX: {
            StateSet child = eval(ts, node->left);
            StateSet res = pre(ts, &child);
            set_free(&child);
            return res;
        }
        case NODE_AX: {
            StateSet child = eval(ts, node->left);
            StateSet not_child = set_complement(&child);
            StateSet pre_not = pre(ts, &not_child);
            StateSet res = set_complement(&pre_not);
            set_free(&child);
            set_free(&not_child);
            set_free(&pre_not);
            return res;
        }
        case NODE_EF: {
            StateSet child = eval(ts, node->left);
            StateSet Y = set_create(ts->num_states);
            while (1) {
                StateSet preY = pre(ts, &Y);
                StateSet candidate = set_union(&child, &preY);
                if (set_equal(&candidate, &Y)) {
                    set_free(&preY);
                    set_free(&child);
                    set_free(&Y);
                    return candidate;
                }
                set_free(&preY);
                set_free(&Y);
                Y = candidate;
            }
        }
        case NODE_AF: {
            StateSet child = eval(ts, node->left);
            StateSet Y = set_create(ts->num_states);
            while (1) {
                StateSet notY = set_complement(&Y);
                StateSet pre_not = pre(ts, &notY);
                StateSet not_pre_not = set_complement(&pre_not);
                StateSet candidate = set_union(&child, &not_pre_not);
                set_free(&notY);
                set_free(&pre_not);
                set_free(&not_pre_not);
                if (set_equal(&candidate, &Y)) {
                    set_free(&child);
                    set_free(&Y);
                    return candidate;
                }
                set_free(&Y);
                Y = candidate;
            }
        }
        case NODE_EG: {
            StateSet child = eval(ts, node->left);
            StateSet Y = set_create(ts->num_states);
            for (int i = 0; i < ts->num_states; i++) Y.data[i] = 1;
            while (1) {
                StateSet preY = pre(ts, &Y);
                StateSet candidate = set_intersection(&child, &preY);
                if (set_equal(&candidate, &Y)) {
                    set_free(&preY);
                    set_free(&child);
                    set_free(&Y);
                    return candidate;
                }
                set_free(&preY);
                set_free(&Y);
                Y = candidate;
            }
        }
        case NODE_AG: {
            StateSet child = eval(ts, node->left);
            StateSet Y = set_create(ts->num_states);
            for (int i = 0; i < ts->num_states; i++) Y.data[i] = 1;
            while (1) {
                StateSet notY = set_complement(&Y);
                StateSet pre_not = pre(ts, &notY);
                StateSet not_pre_not = set_complement(&pre_not);
                StateSet candidate = set_intersection(&child, &not_pre_not);
                set_free(&notY);
                set_free(&pre_not);
                set_free(&not_pre_not);
                if (set_equal(&candidate, &Y)) {
                    set_free(&child);
                    set_free(&Y);
                    return candidate;
                }
                set_free(&Y);
                Y = candidate;
            }
        }
        case NODE_EU: {
            StateSet phi = eval(ts, node->left);
            StateSet psi = eval(ts, node->right);
            StateSet Y = set_create(ts->num_states);
            while (1) {
                StateSet preY = pre(ts, &Y);
                StateSet inter = set_intersection(&phi, &preY);
                StateSet candidate = set_union(&psi, &inter);
                set_free(&preY);
                set_free(&inter);
                if (set_equal(&candidate, &Y)) {
                    set_free(&phi);
                    set_free(&psi);
                    set_free(&Y);
                    return candidate;
                }
                set_free(&Y);
                Y = candidate;
            }
        }
        case NODE_AU: {
            StateSet phi = eval(ts, node->left);
            StateSet psi = eval(ts, node->right);
            StateSet Y = set_create(ts->num_states);
            while (1) {
                StateSet notY = set_complement(&Y);
                StateSet pre_not = pre(ts, &notY);
                StateSet not_pre_not = set_complement(&pre_not);
                StateSet inter = set_intersection(&phi, &not_pre_not);
                StateSet candidate = set_union(&psi, &inter);
                set_free(&notY);
                set_free(&pre_not);
                set_free(&not_pre_not);
                set_free(&inter);
                if (set_equal(&candidate, &Y)) {
                    set_free(&phi);
                    set_free(&psi);
                    set_free(&Y);
                    return candidate;
                }
                set_free(&Y);
                Y = candidate;
            }
        }
    }
    fprintf(stderr, "Unknown node type encountered\n");
    exit(EXIT_FAILURE);
}

static bool satisfies(const TransitionSystem *ts, Node *ast) {
    StateSet result = eval(ts, ast);
    bool ok = true;
    for (int i = 0; i < ts->init_count; i++) {
        int s = ts->init_states[i];
        if (s < 0 || s >= ts->num_states || !result.data[s]) {
            ok = false;
            break;
        }
    }
    set_free(&result);
    return ok;
}

// -------------------- showing why with a path --------------------
// A path through the system that shows why a formula is true or false. It can
// lead into a loop: after the last state it goes back to states[loop] and
// repeats forever.
//
// One path can't show everything. "AG p" being true is about every path, so
// there is nothing to walk through. The path then stops where such a claim is
// left, and the claim is kept in rest.
typedef struct {
    int *states;
    int count;
    int capacity;
    int loop;          // index into states, or -1
    const Node *rest;  // what the path can't show, or NULL
    bool rest_holds;   // whether rest is true or false
    int rest_from;     // rest is about every state from this index on
} Path;

static void path_add(Path *path, int state) {
    if (path->count == path->capacity) {
        int capacity = path->capacity ? path->capacity * 2 : 16;
        int *states = (int *)checked_calloc(capacity, sizeof(int));
        if (path->count) memcpy(states, path->states, path->count * sizeof(int));
        free(path->states);
        path->states = states;
        path->capacity = capacity;
    }
    path->states[path->count++] = state;
}

static void path_free(Path *path) {
    free(path->states);
    path->states = NULL;
}

// True when the labels of a state are enough to see whether the formula holds there.
static bool only_labels(const Node *node) {
    switch (node->type) {
        case NODE_ATOM:
            return true;
        case NODE_NOT:
            return only_labels(node->left);
        case NODE_AND:
        case NODE_OR:
            return only_labels(node->left) && only_labels(node->right);
        default:
            return false;
    }
}

// Follows the fewest steps from the end of the path to a state in goal, passing
// only through states in through. Leaves the path as it is when there is no way.
static bool path_reach(const TransitionSystem *ts, Path *path, const StateSet *through, const StateSet *goal) {
    int start = path->states[path->count - 1];
    int *next = (int *)checked_calloc(ts->num_states, sizeof(int));
    StateSet found = set_create(ts->num_states);
    StateSet frontier = set_create(ts->num_states);
    memcpy(found.data, goal->data, goal->size);
    memcpy(frontier.data, goal->data, goal->size);

    bool grew = true;
    while (!found.data[start] && grew) {
        grew = false;
        StateSet added = set_create(ts->num_states);
        for (int i = 0; i < ts->num_transitions; i++) {
            int u = ts->transitions[i].from;
            int v = ts->transitions[i].to;
            if (frontier.data[v] && through->data[u] && !found.data[u] && !added.data[u]) {
                added.data[u] = 1;
                next[u] = v;
                grew = true;
            }
        }
        for (int s = 0; s < ts->num_states; s++) found.data[s] |= added.data[s];
        set_free(&frontier);
        frontier = added;
    }

    bool reached = found.data[start];
    if (reached) {
        for (int s = start; !goal->data[s];) {
            s = next[s];
            path_add(path, s);
        }
    }
    set_free(&found);
    set_free(&frontier);
    free(next);
    return reached;
}

// Walks through states in stay until one comes up again. Every state in stay
// must have a next state in stay, as the states that satisfy "EG p" do.
static void path_loop(const TransitionSystem *ts, Path *path, const StateSet *stay) {
    int *place = (int *)checked_calloc(ts->num_states, sizeof(int));
    for (int s = 0; s < ts->num_states; s++) place[s] = -1;
    int state = path->states[path->count - 1];
    place[state] = path->count - 1;
    while (path->loop < 0) {
        int next = -1;
        for (int i = 0; i < ts->num_transitions; i++) {
            if (ts->transitions[i].from != state || !stay->data[ts->transitions[i].to]) continue;
            int to = ts->transitions[i].to;
            if (place[to] >= 0) {
                path->loop = place[to];
                break;
            }
            if (next < 0) next = to;
        }
        if (path->loop >= 0 || next < 0) break;
        path_add(path, next);
        place[next] = path->count - 1;
        state = next;
    }
    free(place);
}

static bool holds_at(const TransitionSystem *ts, Node *node, int state) {
    StateSet set = eval(ts, node);
    bool holds = set.data[state];
    set_free(&set);
    return holds;
}

static void explain(const TransitionSystem *ts, Node *node, bool holds, Path *path);

// For a node whose two sides each settle the answer: takes the left one, unless
// only the right one can be shown in full.
static void explain_either(const TransitionSystem *ts, const Node *node, bool holds, Path *path) {
    Path other = {0};
    other.loop = -1;
    path_add(&other, path->states[path->count - 1]);
    explain(ts, node->right, holds, &other);
    int before = path->count;
    explain(ts, node->left, holds, path);
    if (path->rest && !other.rest) {
        path->count = before;
        for (int i = 1; i < other.count; i++) path_add(path, other.states[i]);
        path->loop = other.loop < 0 ? -1 : other.loop + before - 1;
        path->rest = NULL;
    }
    path_free(&other);
}

// Extends the path from its last state to show why node is true or false there.
static void explain(const TransitionSystem *ts, Node *node, bool holds, Path *path) {
    int state = path->states[path->count - 1];
    if (only_labels(node)) return;

    switch (node->type) {
        case NODE_NOT:
            explain(ts, node->left, !holds, path);
            return;
        case NODE_AND:
        case NODE_OR: {
            // "p AND q" is false because of either side, but true because of both.
            bool either_side = (node->type == NODE_OR) == holds;
            if (!either_side) {
                if (only_labels(node->right)) explain(ts, node->left, holds, path);
                else if (only_labels(node->left)) explain(ts, node->right, holds, path);
                else break;
                return;
            }
            bool left = holds_at(ts, node->left, state) == holds;
            bool right = holds_at(ts, node->right, state) == holds;
            if (left && right) {
                explain_either(ts, node, holds, path);
            } else {
                explain(ts, left ? node->left : node->right, holds, path);
            }
            return;
        }
        case NODE_EX:
        case NODE_EF:
        case NODE_AX:
        case NODE_AG: {
            // One state shows it: a next or later one where the inner formula is
            // true (EX, EF) or false (AX, AG).
            bool wanted = node->type == NODE_EX || node->type == NODE_EF;
            if (holds != wanted) break;
            StateSet inner = eval(ts, node->left);
            StateSet other = set_complement(&inner);
            StateSet *goal = wanted ? &inner : &other;
            if (node->type == NODE_EX || node->type == NODE_AX) {
                for (int i = 0; i < ts->num_transitions; i++) {
                    if (ts->transitions[i].from == state && goal->data[ts->transitions[i].to]) {
                        path_add(path, ts->transitions[i].to);
                        break;
                    }
                }
            } else {
                StateSet anywhere = set_union(&inner, &other);
                path_reach(ts, path, &anywhere, goal);
                set_free(&anywhere);
            }
            set_free(&inner);
            set_free(&other);
            explain(ts, node->left, wanted, path);
            return;
        }
        case NODE_EG:
        case NODE_AF: {
            // A loop shows it: the inner formula stays true (EG) or false (AF) forever.
            bool wanted = node->type == NODE_EG;
            if (holds != wanted) break;
            if (!only_labels(node->left)) {
                path->rest = node->left;
                path->rest_holds = wanted;
                path->rest_from = path->count - 1;
            }
            StateSet set = eval(ts, node);
            StateSet other = set_complement(&set);
            path_loop(ts, path, wanted ? &set : &other);
            set_free(&set);
            set_free(&other);
            return;
        }
        case NODE_EU: {
            if (!holds || !only_labels(node->left)) break;
            StateSet through = eval(ts, node->left);
            StateSet goal = eval(ts, node->right);
            path_reach(ts, path, &through, &goal);
            set_free(&through);
            set_free(&goal);
            explain(ts, node->right, true, path);
            return;
        }
        case NODE_AU: {
            // "A[p U q]" is false when p ends before q comes, or q never comes.
            if (holds || !only_labels(node->right)) break;
            StateSet p = eval(ts, node->left);
            StateSet q = eval(ts, node->right);
            StateSet not_p = set_complement(&p);
            StateSet not_q = set_complement(&q);
            StateSet through = set_intersection(&p, &not_q);
            StateSet goal = set_intersection(&not_p, &not_q);
            bool ends = path_reach(ts, path, &through, &goal);
            if (!ends && only_labels(node->left)) {
                StateSet set = eval(ts, node);
                StateSet fails = set_complement(&set);
                path_loop(ts, path, &fails);
                set_free(&set);
                set_free(&fails);
            }
            set_free(&p);
            set_free(&q);
            set_free(&not_p);
            set_free(&not_q);
            set_free(&through);
            set_free(&goal);
            if (ends) explain(ts, node->left, false, path);
            if (ends || only_labels(node->left)) return;
            break;
        }
        default:
            break;
    }
    path->rest = node;
    path->rest_holds = holds;
    path->rest_from = path->count - 1;
}

// Starts at the first starting state where the formula fails, or at the first
// one when it holds in all of them.
static Path find_path(const TransitionSystem *ts, Node *ast) {
    Path path = {0};
    path.loop = -1;
    StateSet result = eval(ts, ast);
    int start = ts->init_states[0];
    for (int i = 0; i < ts->init_count; i++) {
        if (!result.data[ts->init_states[i]]) {
            start = ts->init_states[i];
            break;
        }
    }
    bool holds = result.data[start];
    set_free(&result);
    path_add(&path, start);
    explain(ts, ast, holds, &path);
    return path;
}

// -------------------- input parsing --------------------
static void free_transition_system(TransitionSystem *ts) {
    if (!ts) return;
    for (int s = 0; s < ts->num_states; s++) {
        for (int i = 0; i < ts->label_counts[s]; i++) {
            free(ts->labeling[s][i]);
        }
        free(ts->labeling[s]);
    }
    free(ts->labeling);
    free(ts->label_counts);
    free(ts->init_states);
    free(ts->transitions);
}

static void check_state(const TransitionSystem *ts, int state, const char *where) {
    if (state < 0 || state >= ts->num_states) {
        fail("There is no state %d (in %s). States go from 0 to %d", state, where, ts->num_states - 1);
    }
}

static int read_count(FILE *f, const char *format, int smallest, const char *expected) {
    int count;
    if (fscanf(f, format, &count) != 1 || count < smallest) {
        fail("Expected %s", expected);
    }
    return count;
}

// Reads a file, or standard input when the path is "-".
static void load_transition_system(const char *path, TransitionSystem *ts, char **formula_out) {
    bool from_stdin = strcmp(path, "-") == 0;
    FILE *f = from_stdin ? stdin : fopen(path, "r");
    if (!f) {
        fail("Could not open input file %s", path);
    }

    ts->num_states = read_count(f, " states %d", 1, "'states <n>' with at least 1 state");
    ts->labeling = (char ***)checked_calloc(ts->num_states, sizeof(char **));
    ts->label_counts = (int *)checked_calloc(ts->num_states, sizeof(int));

    ts->init_count = read_count(f, " init %d", 1, "'init <k>' with at least 1 starting state");
    ts->init_states = (int *)checked_calloc(ts->init_count, sizeof(int));
    for (int i = 0; i < ts->init_count; i++) {
        if (fscanf(f, "%d", &ts->init_states[i]) != 1) {
            fail("Expected %d starting states after 'init', found %d", ts->init_count, i);
        }
        check_state(ts, ts->init_states[i], "init");
    }

    ts->num_transitions = read_count(f, " transitions %d", 0, "'transitions <m>'");
    ts->transitions = (Transition *)checked_calloc((size_t)ts->num_transitions + 1, sizeof(Transition));
    for (int i = 0; i < ts->num_transitions; i++) {
        Transition *step = &ts->transitions[i];
        if (fscanf(f, "%d %d", &step->from, &step->to) != 2) {
            fail("Expected %d transitions, found %d", ts->num_transitions, i);
        }
        check_state(ts, step->from, "transitions");
        check_state(ts, step->to, "transitions");
    }

    int label_lines = read_count(f, " labels %d", 0, "'labels <n>'");
    for (int i = 0; i < label_lines; i++) {
        int state, count;
        if (fscanf(f, "%d %d", &state, &count) != 2 || count < 0) {
            fail("Expected %d label lines, found %d", label_lines, i);
        }
        check_state(ts, state, "labels");
        if (ts->labeling[state]) {
            fail("State %d has more than one label line", state);
        }
        ts->labeling[state] = (char **)checked_calloc((size_t)count + 1, sizeof(char *));
        for (int j = 0; j < count; j++) {
            char buf[MAX_LABEL_LEN + 1];
            if (fscanf(f, "%64s", buf) != 1) {
                fail("Expected %d labels for state %d, found %d", count, state, j);
            }
            if (strlen(buf) >= MAX_LABEL_LEN) {
                fail("Labels can have at most %d characters: %s...", MAX_LABEL_LEN - 1, buf);
            }
            ts->labeling[state][j] = checked_strdup(buf);
            ts->label_counts[state]++;
        }
    }

    int c;
    while ((c = fgetc(f)) != '\n' && c != EOF) {
        if (!isspace(c)) {
            fail("Unexpected text after the labels. The formula goes on a line of its own");
        }
    }

    char formula_buf[MAX_FORMULA_LEN];
    if (!fgets(formula_buf, sizeof(formula_buf), f)) {
        fail("Expected a formula on the last line");
    }
    size_t len = strlen(formula_buf);
    if (len > 0 && formula_buf[len - 1] == '\n') {
        formula_buf[len - 1] = '\0';
    } else if (len == sizeof(formula_buf) - 1 && fgetc(f) != EOF) {
        fail("The formula can have at most %d characters", MAX_FORMULA_LEN - 2);
    }
    *formula_out = checked_strdup(formula_buf);
    if (!from_stdin) fclose(f);
}

#ifndef CTL_CHECKER_NO_MAIN
// -------------------- printing --------------------
static void print_formula(const Node *node) {
    static const char *const words[] = {
        [NODE_NOT] = "NOT", [NODE_AND] = "AND", [NODE_OR] = "OR", [NODE_EX] = "EX", [NODE_AX] = "AX",
        [NODE_EF] = "EF",   [NODE_AF] = "AF",   [NODE_EG] = "EG", [NODE_AG] = "AG", [NODE_EU] = "E",
        [NODE_AU] = "A",
    };
    switch (node->type) {
        case NODE_ATOM:
            printf("%s", node->atom);
            return;
        case NODE_AND:
        case NODE_OR:
            printf("(");
            print_formula(node->left);
            printf(" %s ", words[node->type]);
            print_formula(node->right);
            printf(")");
            return;
        case NODE_EU:
        case NODE_AU:
            printf("%s[", words[node->type]);
            print_formula(node->left);
            printf(" U ");
            print_formula(node->right);
            printf("]");
            return;
        default:
            printf("%s ", words[node->type]);
            print_formula(node->left);
    }
}

static void print_path(const Path *path) {
    if (path->rest && path->count == 1 && path->loop < 0) {
        printf("path: none, this answer is about every path\n");
        return;
    }
    printf("path:");
    for (int i = 0; i < path->count; i++) printf(" %d", path->states[i]);
    if (path->loop >= 0) printf(", then back to %d forever", path->states[path->loop]);
    printf("\n");
    if (path->rest) {
        int from = path->states[path->rest_from];
        printf(path->loop < 0 ? "in state %d: " : "in each state from %d on: ", from);
        print_formula(path->rest);
        printf(" is %s\n", path->rest_holds ? "true" : "false");
    }
}

// -------------------- main --------------------
int main(int argc, char **argv) {
    bool show_path = argc == 3 && strcmp(argv[1], "--path") == 0;
    if (argc != 2 && !show_path) {
        fprintf(stderr, "Usage: %s [--path] <input_file>\n", argv[0]);
        fprintf(stderr, "Use - as the input file to read standard input.\n");
        return EXIT_FAILURE;
    }

    TransitionSystem ts = {0};
    char *formula = NULL;
    load_transition_system(argv[argc - 1], &ts, &formula);

    Node *ast = parse_ctl(formula);
    bool result = satisfies(&ts, ast);

    printf(result ? "true\n" : "false\n");
    if (show_path) {
        Path path = find_path(&ts, ast);
        print_path(&path);
        path_free(&path);
    }

    free_ast(ast);
    free(formula);
    free_transition_system(&ts);
    return result ? EXIT_SUCCESS : EXIT_FAILURE;
}
#endif
