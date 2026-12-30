#define _POSIX_C_SOURCE 200809L

#include <assert.h>
#include <stdio.h>

#include "ctl_checker.c"

static TransitionSystem make_simple_ts(void) {
    TransitionSystem ts = {0};
    ts.num_states = 2;
    ts.init_count = 1;
    ts.num_transitions = 2;

    ts.labeling = (char ***)checked_calloc(ts.num_states, sizeof(char **));
    ts.label_counts = (int *)checked_calloc(ts.num_states, sizeof(int));
    ts.init_states = (int *)checked_calloc(ts.init_count, sizeof(int));
    ts.init_states[0] = 0;

    ts.transitions = (Transition *)checked_calloc(ts.num_transitions, sizeof(Transition));
    ts.transitions[0] = (Transition){0, 1};
    ts.transitions[1] = (Transition){1, 1};

    ts.label_counts[0] = 1;
    ts.labeling[0] = (char **)checked_calloc(1, sizeof(char *));
    ts.labeling[0][0] = checked_strdup("q");

    ts.label_counts[1] = 1;
    ts.labeling[1] = (char **)checked_calloc(1, sizeof(char *));
    ts.labeling[1][0] = checked_strdup("p");

    return ts;
}

static TransitionSystem make_linear_ts(void) {
    TransitionSystem ts = {0};
    ts.num_states = 3;
    ts.init_count = 1;
    ts.num_transitions = 3;

    ts.labeling = (char ***)checked_calloc(ts.num_states, sizeof(char **));
    ts.label_counts = (int *)checked_calloc(ts.num_states, sizeof(int));
    ts.init_states = (int *)checked_calloc(ts.init_count, sizeof(int));
    ts.init_states[0] = 0;

    ts.transitions = (Transition *)checked_calloc(ts.num_transitions, sizeof(Transition));
    ts.transitions[0] = (Transition){0, 1};
    ts.transitions[1] = (Transition){1, 2};
    ts.transitions[2] = (Transition){2, 2};

    ts.label_counts[0] = 1;
    ts.labeling[0] = (char **)checked_calloc(1, sizeof(char *));
    ts.labeling[0][0] = checked_strdup("p");

    ts.label_counts[1] = 1;
    ts.labeling[1] = (char **)checked_calloc(1, sizeof(char *));
    ts.labeling[1][0] = checked_strdup("p");

    ts.label_counts[2] = 1;
    ts.labeling[2] = (char **)checked_calloc(1, sizeof(char *));
    ts.labeling[2][0] = checked_strdup("r");

    return ts;
}

static TransitionSystem make_two_init_ts(void) {
    TransitionSystem ts = {0};
    ts.num_states = 2;
    ts.init_count = 2;
    ts.num_transitions = 2;

    ts.labeling = (char ***)checked_calloc(ts.num_states, sizeof(char **));
    ts.label_counts = (int *)checked_calloc(ts.num_states, sizeof(int));
    ts.init_states = (int *)checked_calloc(ts.init_count, sizeof(int));
    ts.init_states[0] = 0;
    ts.init_states[1] = 1;

    ts.transitions = (Transition *)checked_calloc(ts.num_transitions, sizeof(Transition));
    ts.transitions[0] = (Transition){0, 0};
    ts.transitions[1] = (Transition){1, 1};

    ts.label_counts[0] = 1;
    ts.labeling[0] = (char **)checked_calloc(1, sizeof(char *));
    ts.labeling[0][0] = checked_strdup("p");

    ts.label_counts[1] = 0;
    ts.labeling[1] = NULL;

    return ts;
}

static TransitionSystem make_branching_ts(void) {
    TransitionSystem ts = {0};
    ts.num_states = 3;
    ts.init_count = 1;
    ts.num_transitions = 3;

    ts.labeling = (char ***)checked_calloc(ts.num_states, sizeof(char **));
    ts.label_counts = (int *)checked_calloc(ts.num_states, sizeof(int));
    ts.init_states = (int *)checked_calloc(ts.init_count, sizeof(int));
    ts.init_states[0] = 0;

    ts.transitions = (Transition *)checked_calloc(ts.num_transitions, sizeof(Transition));
    ts.transitions[0] = (Transition){0, 1};
    ts.transitions[1] = (Transition){0, 2};
    ts.transitions[2] = (Transition){2, 2};

    ts.label_counts[0] = 0;
    ts.labeling[0] = NULL;

    ts.label_counts[1] = 1;
    ts.labeling[1] = (char **)checked_calloc(1, sizeof(char *));
    ts.labeling[1][0] = checked_strdup("p");

    ts.label_counts[2] = 1;
    ts.labeling[2] = (char **)checked_calloc(1, sizeof(char *));
    ts.labeling[2][0] = checked_strdup("q");

    return ts;
}

static TransitionSystem make_uniform_label_ts(void) {
    TransitionSystem ts = {0};
    ts.num_states = 2;
    ts.init_count = 1;
    ts.num_transitions = 2;

    ts.labeling = (char ***)checked_calloc(ts.num_states, sizeof(char **));
    ts.label_counts = (int *)checked_calloc(ts.num_states, sizeof(int));
    ts.init_states = (int *)checked_calloc(ts.init_count, sizeof(int));
    ts.init_states[0] = 0;

    ts.transitions = (Transition *)checked_calloc(ts.num_transitions, sizeof(Transition));
    ts.transitions[0] = (Transition){0, 1};
    ts.transitions[1] = (Transition){1, 1};

    for (int i = 0; i < ts.num_states; i++) {
        ts.label_counts[i] = 1;
        ts.labeling[i] = (char **)checked_calloc(1, sizeof(char *));
        ts.labeling[i][0] = checked_strdup("q");
    }

    return ts;
}

static void test_set_complement(void) {
    StateSet s = set_create(3);
    s.data[0] = 1;
    s.data[2] = 1;

    StateSet comp = set_complement(&s);
    assert(comp.size == 3);
    assert(comp.data[0] == 0);
    assert(comp.data[1] == 1);
    assert(comp.data[2] == 0);

    set_free(&s);
    set_free(&comp);
}

static void test_set_union_and_intersection(void) {
    StateSet a = set_create(4);
    StateSet b = set_create(4);
    a.data[0] = 1;
    a.data[2] = 1;
    b.data[1] = 1;
    b.data[2] = 1;

    StateSet union_set = set_union(&a, &b);
    StateSet intersection_set = set_intersection(&a, &b);

    assert(union_set.data[0] == 1);
    assert(union_set.data[1] == 1);
    assert(union_set.data[2] == 1);
    assert(union_set.data[3] == 0);

    assert(intersection_set.data[0] == 0);
    assert(intersection_set.data[1] == 0);
    assert(intersection_set.data[2] == 1);
    assert(intersection_set.data[3] == 0);

    set_free(&a);
    set_free(&b);
    set_free(&union_set);
    set_free(&intersection_set);
}

static void test_predecessor_operator(void) {
    TransitionSystem ts = make_simple_ts();
    StateSet target = set_create(ts.num_states);
    target.data[1] = 1;

    StateSet pre_image = pre(&ts, &target);
    assert(pre_image.data[0] == 1);
    assert(pre_image.data[1] == 1);

    set_free(&target);
    set_free(&pre_image);
    free_transition_system(&ts);
}

static void test_satisfies_af_true(void) {
    TransitionSystem ts = make_simple_ts();
    Node *ast = parse_ctl("AF p");

    assert(satisfies(&ts, ast) == true);

    free_ast(ast);
    free_transition_system(&ts);
}

static void test_satisfies_ag_false(void) {
    TransitionSystem ts = make_simple_ts();
    Node *ast = parse_ctl("AG p");

    assert(satisfies(&ts, ast) == false);

    free_ast(ast);
    free_transition_system(&ts);
}

static void test_satisfies_eu_true(void) {
    TransitionSystem ts = make_linear_ts();
    Node *ast = parse_ctl("E[p U r]");

    assert(satisfies(&ts, ast) == true);

    free_ast(ast);
    free_transition_system(&ts);
}

static void test_satisfies_au_true(void) {
    TransitionSystem ts = make_linear_ts();
    Node *ast = parse_ctl("A[p U r]");

    assert(satisfies(&ts, ast) == true);

    free_ast(ast);
    free_transition_system(&ts);
}

static void test_multiple_inits_must_satisfy(void) {
    TransitionSystem ts = make_two_init_ts();
    Node *ast = parse_ctl("p");

    assert(satisfies(&ts, ast) == false);

    free_ast(ast);
    free_transition_system(&ts);
}

static void test_satisfies_ex_and_ax(void) {
    TransitionSystem ts = make_branching_ts();

    Node *exists_next = parse_ctl("EX p");
    Node *all_next = parse_ctl("AX p");

    assert(satisfies(&ts, exists_next) == true);
    assert(satisfies(&ts, all_next) == false);

    free_ast(exists_next);
    free_ast(all_next);
    free_transition_system(&ts);
}

static void test_satisfies_ef_and_eg(void) {
    TransitionSystem ts = make_uniform_label_ts();

    Node *eventually_p = parse_ctl("EF p");
    Node *globally_q = parse_ctl("EG q");

    assert(satisfies(&ts, eventually_p) == false);
    assert(satisfies(&ts, globally_q) == true);

    free_ast(eventually_p);
    free_ast(globally_q);
    free_transition_system(&ts);
}

static void assert_path(TransitionSystem ts, const char *formula, const int *states, int count, int loop, bool complete) {
    Node *ast = parse_ctl(formula);
    Path path = find_path(&ts, ast);

    assert(path.count == count);
    for (int i = 0; i < count; i++) {
        assert(path.states[i] == states[i]);
    }
    assert(path.loop == loop);
    assert((path.rest == NULL) == complete);

    path_free(&path);
    free_ast(ast);
    free_transition_system(&ts);
}

static void test_path_to_a_broken_rule(void) {
    assert_path(make_linear_ts(), "AG p", (int[]){0, 1, 2}, 3, -1, true);
    assert_path(make_simple_ts(), "AX q", (int[]){0, 1}, 2, -1, true);
    assert_path(make_linear_ts(), "A[p U q]", (int[]){0, 1, 2}, 3, -1, true);
}

static void test_path_into_a_loop(void) {
    assert_path(make_simple_ts(), "AF r", (int[]){0, 1}, 2, 1, true);
    assert_path(make_uniform_label_ts(), "EG q", (int[]){0, 1}, 2, 1, true);
    assert_path(make_uniform_label_ts(), "A[q U p]", (int[]){0, 1}, 2, 1, true);
}

static void test_path_to_a_goal(void) {
    assert_path(make_linear_ts(), "EF r", (int[]){0, 1, 2}, 3, -1, true);
    assert_path(make_linear_ts(), "E[p U r]", (int[]){0, 1, 2}, 3, -1, true);
    assert_path(make_branching_ts(), "EX q", (int[]){0, 2}, 2, -1, true);
}

static void test_path_starts_where_the_rule_fails(void) {
    assert_path(make_two_init_ts(), "p", (int[]){1}, 1, -1, true);
}

static void test_no_path_for_every_path(void) {
    assert_path(make_uniform_label_ts(), "AG q", (int[]){0}, 1, -1, false);
    assert_path(make_uniform_label_ts(), "EF p", (int[]){0}, 1, -1, false);
}

static void test_path_picks_the_side_it_can_show(void) {
    assert_path(make_linear_ts(), "AG (p OR r) OR EF r", (int[]){0, 1, 2}, 3, -1, true);
}

int main(void) {
    struct {
        const char *name;
        void (*fn)(void);
    } tests[] = {
        {"set complement", test_set_complement},
        {"set union and intersection", test_set_union_and_intersection},
        {"predecessor operator", test_predecessor_operator},
        {"AF holds", test_satisfies_af_true},
        {"AG falsified", test_satisfies_ag_false},
        {"E until holds", test_satisfies_eu_true},
        {"A until holds", test_satisfies_au_true},
        {"all init states required", test_multiple_inits_must_satisfy},
        {"EX and AX evaluation", test_satisfies_ex_and_ax},
        {"EF fails but EG holds", test_satisfies_ef_and_eg},
        {"path to a broken rule", test_path_to_a_broken_rule},
        {"path into a loop", test_path_into_a_loop},
        {"path to a goal", test_path_to_a_goal},
        {"path starts where the rule fails", test_path_starts_where_the_rule_fails},
        {"no path when the answer is about every path", test_no_path_for_every_path},
        {"path picks the side it can show", test_path_picks_the_side_it_can_show},
    };

    for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); i++) {
        tests[i].fn();
        printf("[pass] %s\n", tests[i].name);
    }

    printf("All C unit tests passed.\n");
    return 0;
}

