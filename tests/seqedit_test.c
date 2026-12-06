/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant) */
/* (JIANT FM V10.8.52 .. V10.8.92, ported) SEQ EDIT: ui_test.c test_seq_edit, run on its own */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
int main(void)
{
    int bad = test_seq_edit();
    bad += test_seq_edit_more();                         /* (v1.4.2: the rest of FM's SEQ EDIT) */
    printf("seqedit: %s\n", bad ? "FAIL" : "all ok");
    return !!bad;
}
