// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Polyteron 

//////////
struct ast_queue_item {
        tree t;

        enum tree_code	code;
        unsigned int	idx;
	unsigned int	is_incomplete;	
};

//////////
struct ast_node_queue {
        splay_tree        sptree;
        unsigned int      index;
	unsigned int	  head;

	vec<struct ast_queue_item*> n_fifo;
};

//////////
enum ast_dump_opts {
        OPT_none		= 0,

        OPT_resolve_names       = 1,
        OPT_resolve_types       = 1 << 1,
        OPT_resolve_consts      = 1 << 2,
	OPT_resolve_all		= OPT_resolve_names | OPT_resolve_types | OPT_resolve_consts, 

	OPT_dump_decls		= 1 << 3,
	OPT_dump_types		= 1 << 4,
	OPT_dump_funcs		= 1 << 5,
	OPT_dump_all 		= OPT_dump_decls | OPT_dump_types | OPT_dump_funcs,

	OPT_mark_include	= 1 << 6,
	OPT_mark_func		= 1 << 7,
	OPT_mark_tu		= 1 << 8,
	OPT_mark_all		= OPT_mark_include | OPT_mark_func | OPT_mark_tu, 

        OPT_no_func_bodies      = 1 << 9,
	OPT_no_locations	= 1 << 10,
	OPT_show_address	= 1 << 11,
	OPT_trace_callbacks	= 1 << 12,
	OPT_events_only		= 1 << 13,
	OPT_function		= 1 << 14,
	OPT_output		= 1 << 15,
	OPT_show_help		= 1 << 30
};

//////////
static const char char_escapes[][3] = {
    "\\0", "01",  "02", "03", "04", "05", "06", "\\a",
    "\\b", "\\t", "\\n","\\v","\\f","\\r","0e", "0f",
    "10", "11", "12", "13", "14", "15", "16", "17",
    "18", "19", "1a", "1b", "1c", "1d", "1e", "1f",
    "  ", " !", " \""," #", " $", " %", " &", " '",
    " (", " )", " *", " +", " ,", " -", " .", " /",
    " 0", " 1", " 2", " 3", " 4", " 5", " 6", " 7",
    " 8", " 9", " :", " ;", " <", " =", " >", " ?",
    " @", " A", " B", " C", " D", " E", " F", " G",
    " H", " I", " J", " K", " L", " M", " N", " O",
    " P", " Q", " R", " S", " T", " U", " V", " W",
    " X", " Y", " Z", " [", " \\"," ]", " ^", " _",
    " `", " a", " b", " c", " d", " e", " f", " g",
    " h", " i", " j", " k", " l", " m", " n", " o",
    " p", " q", " r", " s", " t", " u", " v", " w",
    " x", " y", " z", " {", " |", " }", " ~", "7f",
    "80", "81", "82", "83", "84", "85", "86", "87",
    "88", "89", "8a", "8b", "8c", "8d", "8e", "8f",
    "90", "91", "92", "93", "94", "95", "96", "97",
    "98", "99", "9a", "9b", "9c", "9d", "9e", "9f",
    "a0", "a1", "a2", "a3", "a4", "a5", "a6", "a7",
    "a8", "a9", "aa", "ab", "ac", "ad", "ae", "af",
    "b0", "b1", "b2", "b3", "b4", "b5", "b6", "b7",
    "b8", "b9", "ba", "bb", "bc", "bd", "be", "bf",
    "c0", "c1", "c2", "c3", "c4", "c5", "c6", "c7",
    "c8", "c9", "ca", "cb", "cc", "cd", "ce", "cf",
    "d0", "d1", "d2", "d3", "d4", "d5", "d6", "d7",
    "d8", "d9", "da", "db", "dc", "dd", "de", "df",
    "e0", "e1", "e2", "e3", "e4", "e5", "e6", "e7",
    "e8", "e9", "ea", "eb", "ec", "ed", "ee", "ef",
    "f0", "f1", "f2", "f3", "f4", "f5", "f6", "f7",
    "f8", "f9", "fa", "fb", "fc", "fd", "fe", "ff",
};

extern char *dstr_heap;
extern int   DumpOpts; 
extern FILE *DumpStream;

//////////////////////////////
unsigned int enqueue_node(tree, bool);
int  check_queue(tree);
void setup_tree_queue();
void prune_tree_queue(void *, void *);
void generic_dumper(tree);
bool wanted_function(tree);

extern struct ast_node_queue TreeQueue;


