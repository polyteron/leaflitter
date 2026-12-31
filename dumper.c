// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2022-2026 Polyteron 

#include <new>
#include "gcc-plugin.h"
#include "config.h"
#include "system.h"
#include "coretypes.h"
//#include "cp/cp-tree.h"
#include "c-tree.h"
#include "tree-iterator.h"
#include "tree.h"
#include "tree-pretty-print.h"
#include "tree-dump.h"
#include "langhooks.h"
#include "ggc.h"

#include "dumper.h"

////////////////////////////////////////////////////////////////////////////////
/// QUEUEING

struct ast_node_queue TreeQueue;

////////////////////
unsigned int enqueue_node(tree t, bool is_root) {

	splay_tree_node		spt_node;
	struct ast_queue_item 	*qd_node;


	if(!TreeQueue.sptree)
                setup_tree_queue();

	spt_node = splay_tree_lookup(TreeQueue.sptree, (splay_tree_key)t);

	if(spt_node) {
		qd_node = (struct ast_queue_item *)spt_node->value;

		if(TREE_CODE(t) != qd_node->code) {
			fprintf(stderr, "enqueue_node() - Queued node [%u] as %s, now %s\n", 
					qd_node->idx,
					get_tree_code_name(qd_node->code),
					get_tree_code_name(TREE_CODE(t)));
		}
	}
	else {
		qd_node       = new(struct ast_queue_item);
		qd_node->t    = t;
		qd_node->code = TREE_CODE(t);
		qd_node->idx  = TreeQueue.index++;

		splay_tree_insert(TreeQueue.sptree,(splay_tree_key)t, (splay_tree_value)qd_node);
	}

	if(!spt_node || is_root) 
		TreeQueue.n_fifo.safe_push(qd_node);
	
	return qd_node->idx;
}

////////////////////
int check_queue(tree t) {
	splay_tree_node spt_node;

	if(!TreeQueue.sptree) {
		setup_tree_queue();
		return 0;
	}

	if(spt_node = splay_tree_lookup(TreeQueue.sptree,(splay_tree_key)t)) 
		return 1;
	else 
		return 0;

}
////////////////////
struct ast_queue_item * dequeue_node(struct ast_node_queue *node_q) {

	struct ast_queue_item *qd_node = NULL;

	if(node_q->head < node_q->n_fifo.length()) {
		qd_node = node_q->n_fifo[node_q->head++];

		// Drained, reuse the vector from the start
		if(node_q->head == node_q->n_fifo.length()) {
			node_q->n_fifo.truncate(0);
			node_q->head = 0;
		}
	}

	return qd_node;
};

////////////////////
static void free_spt_val(splay_tree_value value) {
	delete (struct ast_queue_item *)value;
}

////////////////////
static int collect_unmarked(splay_tree_node node, void *data) {

	auto *keys = static_cast<vec<splay_tree_key> *>(data);

	if (!ggc_marked_p((tree)node->key))
		keys->safe_push(node->key);

	return 0;
}

////////////////////
void prune_tree_queue(void *, void *user_data) {

        if(DumpOpts & OPT_trace_callbacks)
                print_callback_trace(NULL_TREE, (struct ll_event_entry *)user_data);

	if (!TreeQueue.sptree)
		return;

	// The C front end can collect between external declarations. Each dump
	// must drain its FIFO synchronously before control returns to GCC.
	gcc_assert(TreeQueue.n_fifo.is_empty());
	vec<splay_tree_key> keys = vNULL;
	splay_tree_foreach(TreeQueue.sptree, collect_unmarked, &keys);

	for (splay_tree_key key : keys)
		splay_tree_remove(TreeQueue.sptree, key);

	keys.release();
}

/////////
struct cstr_obj {
	size_t len;
	const char *cptr;
};

////////////////////////////////////////////////////////////////////////////////
/// FIELD HANDLERS 
///
/// These wrap the macros used to access the GENERIC node fields into functions
/// which can be called by lookup table. This method was selected in order to allow
/// the structure of the GENERIC tree to be defined in a tabular manner for ease
/// of reference and editing.

#define RETURN_BOOL(EVAL) return (EVAL) ? 1 : 0

//// Type fields
bool		m_type_transparent_aggr(tree t) { return TYPE_TRANSPARENT_AGGR(t); } 
bool		m_type_unsigned(tree t)		{ return TYPE_UNSIGNED(t); }
int		m_type_align(tree t) 		{ return TYPE_ALIGN(t); }
int		m_type_precision(tree t) 	{ return TYPE_PRECISION(t); }
tree		m_type_name(tree t)		{ return TYPE_NAME(t); }
tree		m_type_size(tree t)		{ return TYPE_SIZE(t); }
tree		m_type_context(tree t)		{ return TYPE_CONTEXT(t); }
tree		m_type_domain(tree t)		{ return TYPE_DOMAIN(t); }
tree		m_type_fields(tree t)		{ return TYPE_FIELDS(t); }
tree		m_type_values(tree t)		{ return TYPE_VALUES(t); }
tree		m_type_main_variant(tree t)	{ return TYPE_MAIN_VARIANT(t); }
tree		m_type_arg_types(tree t)	{ return TYPE_ARG_TYPES(t); }

void		m_type_qualifiers(tree t) {}; 


int		m_identifier_length(tree t)   	{ return IDENTIFIER_LENGTH(t); }
const char *	m_identifier_pointer(tree t)  	{ return IDENTIFIER_POINTER(t); }

//// Tree type fields
int		m_tree_string_length(tree t)   	{ return TREE_STRING_LENGTH(t); }
const char *	m_tree_string_pointer(tree t)  	{ return TREE_STRING_POINTER(t); }
real_value *	m_tree_real_cst_ptr(tree t)	{ return TREE_REAL_CST_PTR(t); }
tree		m_tree_realpart(tree t)		{ return TREE_REALPART(t); }
tree		m_tree_imagpart(tree t)		{ return TREE_IMAGPART(t); }
bool		m_tree_public(tree t)		{ return TREE_PUBLIC(t); };
bool		m_tree_used(tree t)		{ return TREE_USED(t); }
tree		m_tree_type(tree t)		{ return TREE_TYPE(t); }
tree		m_tree_purpose(tree t)		{ return TREE_PURPOSE(t); }
tree		m_tree_value(tree t)  		{ return TREE_VALUE(t); }
tree		m_tree_chain(tree t)		{ return TREE_CHAIN(t); }
tree 		m_tree_operand_0(tree t)	{ return TREE_OPERAND(t,0); }
tree 		m_tree_operand_1(tree t)	{ return TREE_OPERAND(t,1); }
tree		m_tree_operand_2(tree t)	{ return TREE_OPERAND(t,2); }
tree		m_tree_operand_3(tree t)	{ return TREE_OPERAND(t,3); }

//// Various ungrouped
tree		m_call_expr_fn(tree t)		{ return CALL_EXPR_FN(t); }
tree		m_type_min_value(tree t)	{ return TYPE_MIN_VALUE(t); }
tree		m_type_max_value(tree t)	{ return TYPE_MAX_VALUE(t); }
int		m_constructor_nelts(tree t)	{ return CONSTRUCTOR_NELTS(t); }
tree		m_asm_string(tree t)		{ return ASM_STRING(t); }
tree		m_asm_inputs(tree t)		{ return ASM_INPUTS(t); }
tree		m_asm_outputs(tree t)		{ return ASM_OUTPUTS(t); }
tree		m_asm_clobbers(tree t)		{ return ASM_CLOBBERS(t); }
tree		m_asm_labels(tree t)		{ return ASM_LABELS(t); }

//// Statement fields
tree		m_for_cond(tree t)		{ return FOR_COND(t); }
tree		m_for_expr(tree t)		{ return FOR_EXPR(t); }
tree		m_for_body(tree t)		{ return FOR_BODY(t); }
tree		m_for_scope(tree t)		{ return FOR_SCOPE(t); }
tree		m_while_cond(tree t)		{ return WHILE_COND(t); }
tree		m_while_body(tree t)		{ return WHILE_BODY(t); }
//tree		m_if_cond(tree t)		{ return IF_COND(t); }
//tree		m_if_then(tree t)		{ return IF_THEN(t); }
//tree		m_if_else(tree t)		{ return IF_ELSE(t); }
tree		m_do_cond(tree t)		{ return DO_COND(t); }
tree		m_do_body(tree t)		{ return DO_BODY(t); }
tree		m_switch_stmt_cond(tree t)	{ return SWITCH_STMT_COND(t); }
tree		m_switch_stmt_body(tree t)	{ return SWITCH_STMT_BODY(t); }
tree		m_switch_stmt_type(tree t)	{ return SWITCH_STMT_TYPE(t); }
tree		m_switch_stmt_scope(tree t)	{ return SWITCH_STMT_SCOPE(t); }
tree 		m_case_label(tree t)		{ return CASE_LABEL(t); }
tree		m_case_low(tree t)		{ return CASE_LOW(t); }
tree		m_case_high(tree t)		{ return CASE_HIGH(t); }
tree		m_case_chain(tree t)		{ return CASE_CHAIN(t); }	

//// Declaration fields
bool		m_decl_external(tree t) 	{ return DECL_EXTERNAL(t); }
bool		m_decl_register(tree t) 	{ return DECL_REGISTER(t); }
bool		m_decl_thread_local_p(tree t)   { return DECL_THREAD_LOCAL_P(t); }
int		m_decl_align(tree t)		{ return DECL_ALIGN(t); }
tree		m_decl_name(tree t)	  	{ return DECL_NAME(t); }
tree		m_decl_chain(tree t)		{ return DECL_CHAIN(t); }
tree		m_decl_initial(tree t)   	{ return DECL_INITIAL(t); }
tree		m_decl_context(tree t)   	{ return DECL_CONTEXT(t); }
tree		m_decl_original_type(tree t)    { return DECL_ORIGINAL_TYPE(t); }
tree		m_decl_abstract_origin(tree t)  { return DECL_ABSTRACT_ORIGIN(t); }
tree		m_decl_arguments(tree t) 	{ return DECL_ARGUMENTS(t); }
tree		m_decl_arg_type(tree t)  	{ return DECL_ARG_TYPE(t); }
tree		m_decl_result(tree t)    	{ return DECL_RESULT(t); }
tree		m_decl_size(tree t)	  	{ return DECL_SIZE(t); }
tree		m_decl_saved_tree(tree t)	{ return DECL_SAVED_TREE(t); }
tree		m_decl_field_offset(tree t)	{ return DECL_FIELD_OFFSET(t); }
tree		m_decl_field_bit_offset(tree t)	{ return DECL_FIELD_BIT_OFFSET(t); }
tree		m_decl_field_context(tree t)	{ return DECL_FIELD_CONTEXT(t); }
tree		m_decl_expr_decl(tree t)	{ return DECL_EXPR_DECL(t); }

tree		m_compound_literal_expr_decl_expr(tree t)	
						{ return COMPOUND_LITERAL_EXPR_DECL_EXPR(t); }
void 		m_polyint(tree t)		{ return; }

wide_int	h_wideint(tree t)		{ return wi::to_wide(t); }
struct cstr_obj h_get_cstr(tree t)		{ return { (size_t)(TREE_STRING_LENGTH(t)),
							           TREE_STRING_POINTER(t) }; }


////////////////////////////////////////////////////////////////////////////////
/// Special field handlers, iterators, and conditions which require
/// more logic than simply wrapping a macro in a return expression.

///////////////////
tree	cm_fn_decl_chain(tree t) {
	tree next = DECL_CHAIN(t);

	// Built-in decls chain to each other; stop at the first undeclared one
	return (next && DECL_IS_UNDECLARED_BUILTIN(next)) ? NULL : next;
}

///////////////////
bool	cm_decl_artificial(tree t) {
	// Verify artificiality and return result
	RETURN_BOOL(CODE_CONTAINS_STRUCT(TREE_CODE(t), TS_DECL_COMMON) && DECL_ARTIFICIAL(t)); 
}

////////////////////
tree	cm_decl_assembler_name(tree t) {

	// Verify we have an assembler name different from DECL_NAME, and provide it
	if(HAS_DECL_ASSEMBLER_NAME_P(t) && DECL_ASSEMBLER_NAME_SET_P(t) &&
	   DECL_ASSEMBLER_NAME(t) != DECL_NAME(t)) {
		return DECL_ASSEMBLER_NAME(t);
	}
	else {
		return NULL;
	}
}
	
////////////////////
struct location * get_source_location(tree t) {
	struct location *src = new(struct location);
	
	src->file = NULL;
	src->line = 0;
	src->col  = 0;

	if(EXPR_P(t)) {
		expanded_location xloc = expand_location(EXPR_LOCATION(t));
		if(xloc.file) {
			src->file = xloc.file;
			src->line = xloc.line;
			src->col  = xloc.column;
		}
	}
	else {
		// Elaborated types need artificial declaration stubs
		if(RECORD_OR_UNION_TYPE_P(t) || TREE_CODE(t) == ENUMERAL_TYPE)
		 	t = TYPE_STUB_DECL(t);
	
		if(t && DECL_P(t)) {
			expanded_location xloc = expand_location(DECL_SOURCE_LOCATION(t));
			if(xloc.file) {
				src->file = xloc.file;
				src->line = xloc.line;
				src->col  = xloc.column;
			}
		}
	} 

	return src;
}

char *DstrHeap = NULL;
static char dstr_buffer[1024];

////////////////////
const char * get_cstr_bytes(struct cstr_obj cstr) {

	char *dstr;

        if(cstr.len > (SIZE_MAX - 1) / 3)
                return "[leaflitter: len exceeds max]";

        size_t dst_len = cstr.len * 3;

        const unsigned char *cptr = (const unsigned char *)cstr.cptr;

        if(DstrHeap) {
                delete[] DstrHeap;
                DstrHeap = NULL;
        }

	if((dst_len+1) > 1024) {
		DstrHeap = new (std::nothrow) char[dst_len+1];

		if(!DstrHeap)
			return "[leaflitter: failed to alloc]";

		dstr = DstrHeap;
	}
	else {
		dstr = dstr_buffer;
	}

        size_t j=0;
        for(size_t i=0; i < cstr.len; i++) {
                dstr[j++] = char_escapes[ cptr[i] ][0];
                dstr[j++] = char_escapes[ cptr[i] ][1];
                dstr[j++] = ' ';
        }

        dstr[j] = '\0';

        return dstr;
}
                                                                                 
////////////////////////////////////////////////////////////////////////////////
/// LIST ITERATORS

////////////////////
vec<void *> *	iterate_call_args(tree t) {

	vec<void *> *list = new vec<void *>();
	call_expr_arg_iterator c_itor;
	tree arg;

	FOR_EACH_CALL_EXPR_ARG(arg, c_itor, t) {
		list->safe_push(arg);
	}

	return list;
}

//////////
struct ctor_element {
	tree t_idx,t_val;
};

////////////////////
vec<void *> *	iterate_ctor_elements(tree t) {

	unsigned HOST_WIDE_INT count;

	struct ctor_element *cte = NULL;
	tree 	ctor_idx, ctor_val;

	vec<void *> *list = new vec<void *>();

	FOR_EACH_CONSTRUCTOR_ELT(CONSTRUCTOR_ELTS(t), count, ctor_idx, ctor_val) { 
		cte        = new(struct ctor_element);
		cte->t_idx = ctor_idx;
		cte->t_val = ctor_val;
		list->safe_push(cte);
	}

	return list;
}

////////////////////
vec<void *> *	iterate_vector_cst_list(tree t) {

	vec<void *> *list = new vec<void *>();

	// Element count is a poly_int; it is a plain constant for fixed-length vectors
	unsigned HOST_WIDE_INT nelts = VECTOR_CST_NELTS(t).to_constant();

	for(unsigned HOST_WIDE_INT i = 0; i < nelts; i++) {
		list->safe_push(VECTOR_CST_ELT(t, i));
	}

	return list;
}

////////////////////
vec<void *> *	iterate_statement_list(tree t) {

	vec<void *> *list = new vec<void *>();

	tree_stmt_iterator ts_itor;

	for(ts_itor = tsi_start(t); !tsi_end_p(ts_itor); tsi_next(&ts_itor)) {
		tree st = tsi_stmt(ts_itor);
		list->safe_push(st);
	}

	return list; 
};

////////////////////////////////////////////////////////////////////////////////
/// FIELD TABLE

// Which values the field call handler should expect
enum field_ret_type { 
	FT_invalid,
	FT_none,
	FT_bool,
	FT_int,
	FT_polyint,
	FT_wideint,
	FT_cptr,
	FT_cstr,
	FT_rptr,
	FT_sloc,
	FT_tree,
	FT_list,
	FT_max
};

// More typedefs to ease the casting of function pointers
// for the GENERIC field handler table. 
typedef 	       tree (*fh_tree)(tree);
typedef 	       bool (*fh_bool)(tree);
typedef 	        int (*fh_int)(tree);
typedef 	       void (*fh_polyint)(tree);
typedef		   wide_int (*fh_wideint)(tree);
typedef        real_value * (*fh_real_ptr)(tree);
typedef        const char * (*fh_char_ptr)(tree);
typedef     struct cstr_obj (*fh_cstr)(tree);
typedef       vec<void *> * (*fh_list)(tree);
typedef   struct location * (*fh_location)(tree);

// callback information for field handling nodes
struct generic_field_info {

	const char 		*label;
	enum field_ret_type	type;

	// GENERIC field handler callbacks
	// which return the related type
	union {
		fh_tree		get_tree;
		fh_bool		get_bool;
		fh_int		get_int;
		fh_polyint	get_polyint;
		fh_wideint	get_wideint;
		fh_location	get_location;
		fh_char_ptr	get_char_ptr;
		fh_cstr		get_cstr;
		fh_real_ptr	get_real_ptr;
		fh_list		get_list;
	};
};

// our field table entry for assigning field handlers for nodes
struct generic_field_table {
	enum tree_code	code;
	struct generic_field_info fields[12];
};

////////////////////////////////////////////////////////////////////////////////
/// COMMON FIELD TABLE ENTRY MACROS 

// For each field from a tree node we return one of a few types, but our methods
// for retrieving those values varies by node. These macros below are used
// to simplify building the callback tables for those fields.

//		    Field text label, Field data type,    Field handler ptr union <-> typecast
#define FH_TREE(N,H) 	{ .label = N, .type = FT_tree, 	 .get_tree     = (fh_tree)H     }
#define FH_BOOL(N,H) 	{ .label = N, .type = FT_bool, 	 .get_bool     = (fh_bool)H     }
#define FH_SINT(N,H)	{ .label = N, .type = FT_int,  	 .get_int      = (fh_int)H      }
#define FH_POLY(N,H)	{ .label = N, .type = FT_polyint,.get_polyint  = (fh_polyint)H  }
#define FH_WINT(N,H)	{ .label = N, .type = FT_wideint,.get_wideint  = (fh_wideint)H  }
#define FH_SLOC(N,H)	{ .label = N, .type = FT_sloc, 	 .get_location = (fh_location)H }
#define FH_CPTR(N,H) 	{ .label = N, .type = FT_cptr, 	 .get_char_ptr = (fh_char_ptr)H }
#define FH_CSTR(N,H)	{ .label = N, .type = FT_cstr,   .get_cstr     = (fh_cstr)H     }
#define FH_RPTR(N,H) 	{ .label = N, .type = FT_rptr, 	 .get_real_ptr = (fh_real_ptr)H }
#define FH_LIST(N,H)	{ .label = N, .type = FT_list, 	 .get_list     = (fh_list)H     }

// Node is empty, just print the name
#define NO_FIELDS		   { NULL, FT_none,    NULL }

// Many nodes have a common set of fields. We use these to represent them
// rather than repeat all the individual field definitions.

// Typical expressions without named fields
#define COMMON_UNARY_EXPR_FIELDS     FH_TREE("type",	&m_tree_type),		  \
				     FH_SLOC("loc",	&get_source_location), \
				     FH_TREE("operand",	&m_tree_operand_0)	  \

#define COMMON_BINARY_EXPR_FIELDS    FH_TREE("type",	&m_tree_type),		  \
				     FH_SLOC("loc",	&get_source_location), \
				     FH_TREE("A",	&m_tree_operand_0),	  \
				     FH_TREE("B",	&m_tree_operand_1)	  \

// Expressions with specific field names
#define UNARY_EXPR_FIELD(A)	     FH_TREE("type",	&m_tree_type),		  \
				     FH_SLOC("loc",	&get_source_location), \
				     FH_TREE(A,		&m_tree_operand_0)	  \

#define BINARY_EXPR_FIELDS(A,B)      FH_TREE("type", 	&m_tree_type),		  \
				     FH_SLOC("loc",  	&get_source_location), \
				     FH_TREE(A,      	&m_tree_operand_0),	  \
				     FH_TREE(B,      	&m_tree_operand_1)	  \

#define TERNARY_EXPR_FIELDS(A,B,C)   FH_TREE("type",	&m_tree_type),		  \
				     FH_SLOC("loc",	&get_source_location), \
				     FH_TREE(A,		&m_tree_operand_0),	  \
				     FH_TREE(B,		&m_tree_operand_1),  	  \
				     FH_TREE(C,		&m_tree_operand_2)	  \

////////////////////////////////////////////////////////////////////////////////
/// FIELD TABLE DEFINITION

// The field definition table maps field handlers to fields available
// for many nodes. Not all nodes are defined, some are C++, some belong 
// to other languages, some are for different architectures.
//
// You should also assume that not all fields are configured for access
// in this manner as well, as I focused on those most relevant. For a
// complete list you should reference the GCC internals document or 
// appropriate source file. (often tree.def, or tree.h)

// TREE TABLE v14.3.1 BEGIN >>
struct generic_field_table FieldTable[] = {
{ERROR_MARK},
{IDENTIFIER_NODE,	{ FH_SINT("length",	&m_identifier_length),
			  FH_CPTR("string", 	&m_identifier_pointer) }},

{TREE_LIST,		{ FH_TREE("name",	&m_tree_purpose),
			  FH_TREE("value",	&m_tree_value),
			  FH_TREE("chain",	&m_tree_chain) }},

{TREE_VEC},
{BLOCK},
{OFFSET_TYPE},

{ENUMERAL_TYPE,		{ FH_BOOL("unsigned",	&m_type_unsigned),
			  FH_SINT("align",	&m_type_align),
			  FH_TREE("name", 	&m_type_name),
			  FH_TREE("size",	&m_type_size),
			  FH_TREE("scope",	&m_type_context),
			  FH_SLOC("loc",	&get_source_location),
			  FH_TREE("values",	&m_type_values) }},

{BOOLEAN_TYPE,		{ FH_TREE("name", 	&m_type_name),
			  FH_SINT("align",	&m_type_align),
			  FH_TREE("size",	&m_type_size) }},

{INTEGER_TYPE,		{ FH_TREE("name", 	&m_type_name),
			  FH_TREE("min",	&m_type_min_value),
			  FH_TREE("max",	&m_type_max_value),
			  FH_BOOL("unsigned",	&m_type_unsigned),
			  FH_SINT("align",	&m_type_align),
		 	  FH_TREE("size",	&m_type_size) }},

{BITINT_TYPE},
{REAL_TYPE,		{ FH_TREE("name", 	&m_type_name),
			  FH_SINT("align",	&m_type_align),
			  FH_TREE("size",	&m_type_size) }},

{POINTER_TYPE,		{ FH_TREE("name", 	&m_type_name),
			  FH_SINT("align",	&m_type_align),
			  FH_TREE("size",	&m_type_size),
			  FH_TREE("deref_type",	&m_tree_type) }},

{REFERENCE_TYPE},
{NULLPTR_TYPE},
{FIXED_POINT_TYPE},

{COMPLEX_TYPE,		{ FH_TREE("name", 	&m_type_name),
			  FH_SINT("align",	&m_type_align),
			  FH_TREE("size",	&m_type_size),
			  FH_TREE("base_type", 	&m_tree_type) }},

{VECTOR_TYPE,		{ FH_TREE("name",       &m_type_name),
                          FH_TREE("type",       &m_tree_type) }},

{ARRAY_TYPE,		{ FH_TREE("name",	&m_type_name),
			  FH_TREE("type",	&m_tree_type),
			  FH_SINT("align",	&m_type_align),
			  FH_TREE("size",	&m_type_size),
			  FH_TREE("domain",	&m_type_domain) }},

{RECORD_TYPE,		{ FH_TREE("name", 	&m_type_name),
			  FH_SINT("align",	&m_type_align),
			  FH_TREE("size",	&m_type_size),
			  FH_TREE("scope",	&m_type_context),
			  FH_SLOC("loc",	&get_source_location),
			  FH_TREE("fields",	&m_type_fields) }},

{UNION_TYPE,		{ FH_TREE("name", 	&m_type_name),
			  FH_SINT("align",	&m_type_align),
			  FH_TREE("size",	&m_type_size),
			  FH_TREE("scope",	&m_type_context),
			  FH_SLOC("loc",	&get_source_location),
			  FH_TREE("fields",	&m_type_fields) }},

{QUAL_UNION_TYPE},

{VOID_TYPE,		{ FH_TREE("name", 	&m_type_name) }},

{FUNCTION_TYPE,		{ FH_TREE("name", 	&m_type_name),
			  FH_TREE("returns",	&m_tree_type),
			  FH_TREE("params",	&m_type_arg_types) }},
{METHOD_TYPE},
{LANG_TYPE},
{OPAQUE_TYPE},
{VOID_CST,		{ FH_TREE("type",       &m_tree_type) }}, 

{INTEGER_CST,		{ FH_TREE("type",	&m_tree_type), 
			  FH_WINT("value",	&h_wideint) }},
{POLY_INT_CST},		// !x86

{REAL_CST,		{ FH_TREE("type",	&m_tree_type), 
			  FH_RPTR("value",	&m_tree_real_cst_ptr) }},
{FIXED_CST},		// !x86
{COMPLEX_CST,		{ FH_TREE("type",       &m_tree_type), 
			  FH_TREE("real",	&m_tree_realpart),
			  FH_TREE("imag",	&m_tree_imagpart) }},

{VECTOR_CST,		{ FH_TREE("type",       &m_tree_type), 
                          FH_LIST("N",		&iterate_vector_cst_list) }},

{STRING_CST,		{ FH_SINT("length",	&m_tree_string_length),
                          FH_CSTR("value",      &h_get_cstr) }},

{FUNCTION_DECL,		{ FH_TREE("name",	&m_decl_name),
			  FH_TREE("type",	&m_tree_type), 
			  FH_TREE("args",	&m_decl_arguments),
			  FH_TREE("scope",	&m_decl_context),
			  FH_SLOC("loc",	&get_source_location),
			  FH_BOOL("is_extern",	&m_decl_external),
			  FH_BOOL("is_public",	&m_tree_public),
			  FH_TREE("chain",	&cm_fn_decl_chain),
			  FH_TREE("result",	&m_decl_result),
			  FH_TREE("body",	&m_decl_saved_tree) }},

{LABEL_DECL,		{ FH_TREE("name",	&m_decl_name),
			  FH_TREE("scope",	&m_decl_context),
			  FH_SLOC("loc",	&get_source_location),
			  FH_TREE("chain",	&m_decl_chain) }},

{FIELD_DECL,		{ FH_TREE("name",	&m_decl_name),
			  FH_TREE("type",	&m_tree_type), 
			  FH_TREE("scope",	&m_decl_field_context),
			  FH_TREE("offset",	&m_decl_field_offset),
			  FH_TREE("offset_bits",&m_decl_field_bit_offset),
			  FH_SLOC("loc",	&get_source_location),
			  FH_TREE("initial",	&m_decl_initial),	
			  FH_TREE("size",	&m_decl_size),
			  FH_SINT("align",	&m_decl_align),
			  FH_TREE("chain",	&m_decl_chain) }},

{VAR_DECL,		{ FH_TREE("name",	&m_decl_name),
			  FH_TREE("type",	&m_tree_type), 
			  FH_TREE("scope",	&m_decl_context),
			  FH_TREE("initial",	&m_decl_initial),
			  FH_SLOC("loc",	&get_source_location),
			  FH_BOOL("is_extern",	&m_decl_external),
			  FH_BOOL("is_public",	&m_tree_public),
			  FH_BOOL("is_used",	&m_tree_used),
			  FH_TREE("chain",	&m_decl_chain) }},

{CONST_DECL,		{ FH_TREE("name",	&m_decl_name),
			  FH_TREE("type",	&m_tree_type), 
			  FH_TREE("scope",	&m_decl_context),
			  FH_TREE("initial",	&m_decl_initial),	
			  FH_SLOC("loc",	&get_source_location),
			  FH_TREE("chain",	&m_decl_chain) }},

{PARM_DECL,		{ FH_TREE("name",	&m_decl_name),
			  FH_TREE("scope",	&m_decl_context),
			  FH_TREE("type",	&m_tree_type),     // parameter type
//			  FH_TREE("type",	&m_decl_arg_type), // argument type (possibly promoted)
			  FH_SLOC("loc",	&get_source_location),
			  FH_BOOL("is_register",&m_decl_register),
			  FH_BOOL("is_used",	&m_tree_used),
			  FH_TREE("chain",	&m_decl_chain) }},

{TYPE_DECL,		{ FH_TREE("name",	&m_decl_name),
			  FH_TREE("scope",	&m_decl_context),
			  FH_TREE("type",	&m_tree_type), 
			  FH_TREE("type_def",	&m_decl_original_type),
			  FH_SLOC("loc",	&get_source_location),
			  FH_BOOL("is_public",	&m_tree_public),
			  FH_TREE("chain",	&m_decl_chain) }},

{RESULT_DECL,		{ FH_TREE("type",	&m_tree_type), 
			  FH_TREE("scope",	&m_decl_context),
			  FH_SLOC("loc",	&get_source_location),
			  FH_BOOL("is_extern",	&m_decl_external),
			  FH_BOOL("is_public",	&m_tree_public),
			  FH_TREE("chain",	&m_decl_chain) }},
{DEBUG_EXPR_DECL},
{DEBUG_BEGIN_STMT,	{ FH_SLOC("loc",	&get_source_location) }},
{NAMESPACE_DECL},
{IMPORTED_DECL},
{NAMELIST_DECL},
{TRANSLATION_UNIT_DECL,	{ FH_TREE("name",	&m_decl_name) }}, 

{COMPONENT_REF,		{ BINARY_EXPR_FIELDS("record", "field") }}, 
{BIT_FIELD_REF,		{ TERNARY_EXPR_FIELDS("lvalue", "sz_bits","offset_bits") }},
{ARRAY_REF,		{ BINARY_EXPR_FIELDS("array", "subscript") }},

{ARRAY_RANGE_REF},

{REALPART_EXPR,		{ UNARY_EXPR_FIELD("complex") }}, 
{IMAGPART_EXPR,		{ UNARY_EXPR_FIELD("complex") }}, 
{VIEW_CONVERT_EXPR,	{ UNARY_EXPR_FIELD("value")   }}, 
{INDIRECT_REF,		{ UNARY_EXPR_FIELD("lvalue")  }},

{OBJ_TYPE_REF},

{CONSTRUCTOR,		{ FH_TREE("type", &m_tree_type),
			  FH_SINT("num",  &m_constructor_nelts ),
			  FH_LIST("N",	  &iterate_ctor_elements ) }},

{COMPOUND_EXPR,		{ BINARY_EXPR_FIELDS("comp_expr","value_expr") }}, 

{MODIFY_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},

{INIT_EXPR,		{ BINARY_EXPR_FIELDS("decl_ref", "value") }}, 
{TARGET_EXPR,		{ TERNARY_EXPR_FIELDS("var_decl", "expr", "cleanup") }},
{COND_EXPR,		{ TERNARY_EXPR_FIELDS("cond","then","else") }}, 

{VEC_DUPLICATE_EXPR},
{VEC_SERIES_EXPR},
{VEC_COND_EXPR},
{VEC_PERM_EXPR},

// This is the true definition for the BIND_EXPR tree, where body references the code
// and block refers to the structure that contains scope information.
//{BIND_EXPR,		{ TERNARY_EXPR_FIELDS("declarations","body","block") }},

// The implemented definition below is to simply reference the code extent to which
// the variables are bound without exposing the entire structure.
{BIND_EXPR,		{ BINARY_EXPR_FIELDS("declarations","scope") }},

{CALL_EXPR,		{ FH_TREE("type", &m_tree_type),
			  FH_SLOC("loc",  &get_source_location),
			  FH_TREE("fn",   &m_call_expr_fn), 
			  FH_LIST("args", &iterate_call_args) }}, 
{WITH_CLEANUP_EXPR},
{CLEANUP_POINT_EXPR},
{PLACEHOLDER_EXPR},

{PLUS_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},
{MINUS_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},
{MULT_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},
{POINTER_PLUS_EXPR,	{ COMMON_BINARY_EXPR_FIELDS }},
{POINTER_DIFF_EXPR,	{ COMMON_BINARY_EXPR_FIELDS }},

{MULT_HIGHPART_EXPR},

{TRUNC_DIV_EXPR,	{ COMMON_BINARY_EXPR_FIELDS }},
{CEIL_DIV_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},
{FLOOR_DIV_EXPR,	{ COMMON_BINARY_EXPR_FIELDS }},
{ROUND_DIV_EXPR,	{ COMMON_BINARY_EXPR_FIELDS }},
{TRUNC_MOD_EXPR,	{ COMMON_BINARY_EXPR_FIELDS }},
{CEIL_MOD_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},
{FLOOR_MOD_EXPR,	{ COMMON_BINARY_EXPR_FIELDS }},
{ROUND_MOD_EXPR,	{ COMMON_BINARY_EXPR_FIELDS }},
{RDIV_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},
{EXACT_DIV_EXPR,	{ COMMON_BINARY_EXPR_FIELDS }},
{FIX_TRUNC_EXPR,	{ COMMON_UNARY_EXPR_FIELDS  }}, 
{FLOAT_EXPR,		{ COMMON_UNARY_EXPR_FIELDS  }}, 
{NEGATE_EXPR,		{ COMMON_UNARY_EXPR_FIELDS  }}, 
{MIN_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},
{MAX_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},
{ABS_EXPR,		{ COMMON_UNARY_EXPR_FIELDS  }}, 
{ABSU_EXPR,		{ COMMON_UNARY_EXPR_FIELDS  }}, 
{LSHIFT_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},
{RSHIFT_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},
{LROTATE_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},
{RROTATE_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},
{BIT_IOR_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},
{BIT_XOR_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},
{BIT_AND_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},
{BIT_NOT_EXPR,		{ COMMON_UNARY_EXPR_FIELDS  }}, 
{TRUTH_ANDIF_EXPR,	{ COMMON_BINARY_EXPR_FIELDS }},
{TRUTH_ORIF_EXPR,	{ COMMON_BINARY_EXPR_FIELDS }},
{TRUTH_AND_EXPR,	{ COMMON_BINARY_EXPR_FIELDS }},
{TRUTH_OR_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},
{TRUTH_XOR_EXPR,	{ COMMON_BINARY_EXPR_FIELDS }},
{TRUTH_NOT_EXPR,	{ COMMON_UNARY_EXPR_FIELDS  }}, 
{LT_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},
{LE_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},
{GT_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},
{GE_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},

{LTGT_EXPR},

{EQ_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},
{NE_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},

{UNORDERED_EXPR},
{ORDERED_EXPR},

{UNLT_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},
{UNLE_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},
{UNGT_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},
{UNGE_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},
{UNEQ_EXPR,		{ COMMON_BINARY_EXPR_FIELDS }},

{RANGE_EXPR},
{PAREN_EXPR},

{CONVERT_EXPR,		{ COMMON_UNARY_EXPR_FIELDS  }}, 

{ADDR_SPACE_CONVERT_EXPR},
{FIXED_CONVERT_EXPR},

{NOP_EXPR,		{ COMMON_UNARY_EXPR_FIELDS  }}, 
{NON_LVALUE_EXPR,	{ COMMON_UNARY_EXPR_FIELDS  }}, 

{COMPOUND_LITERAL_EXPR,	{ FH_TREE("type",	&m_tree_type),
			  FH_SLOC("loc",	&get_source_location),
			  FH_TREE("decl_expr",	&m_compound_literal_expr_decl_expr) }},

{SAVE_EXPR,		{ COMMON_UNARY_EXPR_FIELDS  }}, 
{ADDR_EXPR,		{ COMMON_UNARY_EXPR_FIELDS  }}, 

{FDESC_EXPR},
{BIT_INSERT_EXPR},
{COMPLEX_EXPR},

{CONJ_EXPR,		{ COMMON_UNARY_EXPR_FIELDS  }}, 
{PREDECREMENT_EXPR,	{ COMMON_BINARY_EXPR_FIELDS }},
{PREINCREMENT_EXPR,	{ COMMON_BINARY_EXPR_FIELDS }},
{POSTDECREMENT_EXPR,	{ COMMON_BINARY_EXPR_FIELDS }},
{POSTINCREMENT_EXPR,	{ COMMON_BINARY_EXPR_FIELDS }},

{VA_ARG_EXPR,		{ UNARY_EXPR_FIELD("va_list") }},

{TRY_CATCH_EXPR},
{TRY_FINALLY_EXPR,      { BINARY_EXPR_FIELDS("body", "cleanup") }},
{EH_ELSE_EXPR},

{DECL_EXPR,		{ FH_TREE("decl",	 &m_decl_expr_decl) }}, 

{LABEL_EXPR,		{ UNARY_EXPR_FIELD("label_decl") }}, 
{GOTO_EXPR,		{ UNARY_EXPR_FIELD("label_decl") }}, 
{RETURN_EXPR,		{ UNARY_EXPR_FIELD("ret_expr") }}, 

{EXIT_EXPR},
{LOOP_EXPR},
{SWITCH_EXPR},

{CASE_LABEL_EXPR,	{ FH_TREE("case_cst",	&m_case_low),
			  FH_TREE("case_high",	&m_case_high),
			  FH_TREE("case_label",	&m_case_label),
			  FH_TREE("chain",	&m_case_chain) }},

{ASM_EXPR,		{ FH_TREE("asm_op",	&m_asm_string),
			  FH_TREE("inputs",	&m_asm_inputs),
			  FH_TREE("outputs",	&m_asm_outputs),
			  FH_TREE("clobbers",	&m_asm_clobbers),
			  FH_TREE("labels",	&m_asm_labels) }},
{SSA_NAME},
{CATCH_EXPR},
{EH_FILTER_EXPR},
{SCEV_KNOWN},
{SCEV_NOT_KNOWN},
{POLYNOMIAL_CHREC},

{STATEMENT_LIST,	{ FH_LIST("N", &iterate_statement_list) }},

{ASSERT_EXPR},
{TREE_BINFO},
{WITH_SIZE_EXPR},
{REALIGN_LOAD_EXPR},
{TARGET_MEM_REF},
{MEM_REF},
{OACC_PARALLEL},
{OACC_KERNELS},
{OACC_SERIAL},
{OACC_DATA},
{OACC_HOST_DATA},
{OMP_PARALLEL},
{OMP_TASK},
{OMP_FOR},
{OMP_SIMD},
{OMP_DISTRIBUTE},
{OMP_TASKLOOP},
{OMP_LOOP},
{OACC_LOOP},
{OMP_TEAMS},
{OMP_TARGET_DATA},
{OMP_TARGET},
{OMP_SECTIONS},
{OMP_ORDERED},
{OMP_CRITICAL},
{OMP_SINGLE},
{OMP_SCOPE},
{OMP_TASKGROUP},
{OMP_MASKED},
{OMP_SCAN},
{OMP_SECTION},
{OMP_STRUCTURED_BLOCK},
{OMP_MASTER},
{OACC_CACHE},
{OACC_DECLARE},
{OACC_ENTER_DATA},
{OACC_EXIT_DATA},
{OACC_UPDATE},
{OMP_TARGET_UPDATE},
{OMP_TARGET_ENTER_DATA},
{OMP_TARGET_EXIT_DATA},
{OMP_ATOMIC},
{OMP_ATOMIC_READ},
{OMP_ATOMIC_CAPTURE_OLD},
{OMP_ATOMIC_CAPTURE_NEW},
{OMP_CLAUSE},
{OMP_ARRAY_SECTION},
{TRANSACTION_EXPR},
{DOT_PROD_EXPR},
{WIDEN_SUM_EXPR},
{SAD_EXPR},
{WIDEN_MULT_EXPR},
{WIDEN_MULT_PLUS_EXPR},
{WIDEN_MULT_MINUS_EXPR},
{WIDEN_LSHIFT_EXPR},
{VEC_WIDEN_MULT_HI_EXPR},
{VEC_WIDEN_MULT_LO_EXPR},
{VEC_WIDEN_MULT_EVEN_EXPR},
{VEC_WIDEN_MULT_ODD_EXPR},
{VEC_UNPACK_HI_EXPR},
{VEC_UNPACK_LO_EXPR},
{VEC_UNPACK_FLOAT_HI_EXPR},
{VEC_UNPACK_FLOAT_LO_EXPR},
{VEC_UNPACK_FIX_TRUNC_HI_EXPR},
{VEC_UNPACK_FIX_TRUNC_LO_EXPR},
{VEC_PACK_TRUNC_EXPR},
{VEC_PACK_SAT_EXPR},
{VEC_PACK_FIX_TRUNC_EXPR},
{VEC_PACK_FLOAT_EXPR},
{VEC_WIDEN_LSHIFT_HI_EXPR},
{VEC_WIDEN_LSHIFT_LO_EXPR},
{PREDICT_EXPR},
{OPTIMIZATION_NODE},
{TARGET_OPTION_NODE},
{ANNOTATE_EXPR},
{LAST_AND_UNUSED_TREE_CODE},
{C_MAYBE_CONST_EXPR},
{EXCESS_PRECISION_EXPR},
{USERDEF_LITERAL},
{SIZEOF_EXPR,		{ COMMON_UNARY_EXPR_FIELDS }}, 
{PAREN_SIZEOF_EXPR,	{ COMMON_UNARY_EXPR_FIELDS }}, 

{FOR_STMT,		{ FH_TREE("cond",	&m_for_cond),
			  FH_TREE("expr",	&m_for_expr),
			  FH_TREE("scope",	&m_for_scope),
			  FH_TREE("body",	&m_for_body) }},

{WHILE_STMT,		{ FH_TREE("cond",	&m_while_cond),
			  FH_TREE("body",	&m_while_body) }},

{DO_STMT,		{ FH_TREE("cond",	&m_do_cond),
			  FH_TREE("body",	&m_do_body) }},

{BREAK_STMT,		{ NO_FIELDS }}, 
{CONTINUE_STMT,		{ NO_FIELDS }}, 

{SWITCH_STMT,		{ FH_TREE("type",	&m_switch_stmt_type),  
			  FH_TREE("cond",	&m_switch_stmt_cond), 
			  FH_TREE("body",	&m_switch_stmt_body), 
			  FH_TREE("scope",	&m_switch_stmt_scope) }},

{CONCEPT_DECL},
{UNCONSTRAINED_ARRAY_TYPE},
{UNCONSTRAINED_ARRAY_REF},
{LOAD_EXPR},
{NULL_EXPR},
{PLUS_NOMOD_EXPR},
{MINUS_NOMOD_EXPR},
{POWER_EXPR},
{ATTR_ADDR_EXPR},
{STMT_STMT},
{LOOP_STMT},
{EXIT_STMT},
{C_TOKEN_VEC},
{OFFSET_REF},
{PTRMEM_CST},
{NEW_EXPR},
{VEC_NEW_EXPR},
{DELETE_EXPR},
{VEC_DELETE_EXPR},
{SCOPE_REF},
{MEMBER_REF},
{TYPE_EXPR},
{AGGR_INIT_EXPR},
{VEC_INIT_EXPR},
{THROW_EXPR},
{EMPTY_CLASS_EXPR},
{BASELINK},
{TEMPLATE_DECL},
{TEMPLATE_PARM_INDEX},
{TEMPLATE_TEMPLATE_PARM},
{TEMPLATE_TYPE_PARM},
{TYPENAME_TYPE},
{TYPEOF_TYPE},
{BOUND_TEMPLATE_TEMPLATE_PARM},
{UNBOUND_CLASS_TEMPLATE},
{USING_DECL},
{USING_STMT},
{DEFERRED_PARSE},
{DEFERRED_NOEXCEPT},
{TEMPLATE_ID_EXPR},
{OVERLOAD},
{BINDING_VECTOR},
{PSEUDO_DTOR_EXPR},
{MODOP_EXPR},
{CAST_EXPR},
{REINTERPRET_CAST_EXPR},
{CONST_CAST_EXPR},
{STATIC_CAST_EXPR},
{DYNAMIC_CAST_EXPR},
{IMPLICIT_CONV_EXPR},
{DOTSTAR_EXPR},
{TYPEID_EXPR},
{NOEXCEPT_EXPR},
{SPACESHIP_EXPR},
{CTOR_INITIALIZER},
{TRY_BLOCK},
{EH_SPEC_BLOCK},
{HANDLER},
{MUST_NOT_THROW_EXPR},
{CLEANUP_STMT},
{IF_STMT},	// C++ only
		/*{{ "cond",  FT_tree, &m_if_cond}, 
		 { "then",  FT_tree, &m_if_then}, 
		 { "else",  FT_tree, &m_if_else}, 
		 { "scope", FT_tree, &m_if_scope}}}, */
{RANGE_FOR_STMT},
{EXPR_STMT},
{TAG_DEFN},
{OFFSETOF_EXPR},
{ADDRESSOF_EXPR},
{ARROW_EXPR},
{ALIGNOF_EXPR},
{AT_ENCODE_EXPR},
{STMT_EXPR},
{UNARY_PLUS_EXPR},
{STATIC_ASSERT},
{TYPE_ARGUMENT_PACK},
{NONTYPE_ARGUMENT_PACK},
{TYPE_PACK_EXPANSION},
{EXPR_PACK_EXPANSION},
{ARGUMENT_PACK_SELECT},
{UNARY_LEFT_FOLD_EXPR},
{UNARY_RIGHT_FOLD_EXPR},
{BINARY_LEFT_FOLD_EXPR},
{BINARY_RIGHT_FOLD_EXPR},
{BIT_CAST_EXPR},
{TRAIT_EXPR},
{TRAIT_TYPE},
{LAMBDA_EXPR},
{DECLTYPE_TYPE},
{BASES},
{DEPENDENT_OPERATOR_TYPE},
{TEMPLATE_INFO},
{OMP_DEPOBJ},
{CONSTRAINT_INFO},
{WILDCARD_DECL},
{REQUIRES_EXPR},
{SIMPLE_REQ},
{TYPE_REQ},
{COMPOUND_REQ},
{NESTED_REQ},
{ATOMIC_CONSTR},
{CONJ_CONSTR},
{DISJ_CONSTR},
{CHECK_CONSTR},
{CO_AWAIT_EXPR},
{CO_YIELD_EXPR},
{CO_RETURN_EXPR},
{ASSERTION_STMT},
{PRECONDITION_STMT},
{POSTCONDITION_STMT},
{UNSIGNED_RSHIFT_EXPR},
{FLOAT_MOD_EXPR},
{FUNCFRAME_INFO},
{SET_TYPE},
{CLASS_INTERFACE_TYPE},
{CLASS_IMPLEMENTATION_TYPE},
{CATEGORY_INTERFACE_TYPE},
{CATEGORY_IMPLEMENTATION_TYPE},
{PROTOCOL_INTERFACE_TYPE},
{KEYWORD_DECL},
{INSTANCE_METHOD_DECL},
{CLASS_METHOD_DECL},
{PROPERTY_DECL},
{MESSAGE_SEND_EXPR},
{CLASS_REFERENCE_EXPR},
{PROPERTY_REF},
{MAX_TREE_CODES}
};

// TREE TABLE END <<

////////////////////////////////////////////////////////////////////////////////
/// TREE HANDLER
////////////////////
const char *	location_to_str(struct location *loc) {

	static char src_string[1024];
	char *result = NULL;
	const char *empty  = "(none)";

	if(loc && loc->file) {
		snprintf(src_string,1024,"%s:%d:%d", loc->file, loc->line,loc->col);
		result = src_string;
	}

	delete(loc);

	return result ? result : empty; 
}

////////////////////
// NUL-terminated strings of up to 64 printable ASCII characters
// are safe for printing with plain libc string handling
static bool printable_cstr(struct cstr_obj s) {

        if(!s.len) 
                return false;

        size_t len = s.len - 1;

        if(len > 64 || s.cptr[len] != '\0')
                return false;

        for(size_t i=0; i < len; i++) {
                unsigned char c = s.cptr[i];

                if(c < 0x20 || c > 0x7e)
                        return false;
        }

        return true;
}

////////////////////
// For resolving numeric constants from tree node references
// when specified by plugin option 'resolve=consts'
void print_numeric_const(tree t) {

	char vbuff[32];

	fprintf(DumpStream, "(");

	enum tree_code tc = TREE_CODE(t);			

	if(tc == INTEGER_CST) {
		print_dec(h_wideint(t), DumpStream, TYPE_SIGN(TREE_TYPE(t)));
	}
	else if(tc == REAL_CST) {
		real_to_decimal(vbuff, m_tree_real_cst_ptr(t), sizeof(vbuff), 0, 1);
		fprintf(DumpStream, "%s", vbuff);
	}

	fprintf(DumpStream, ")");

        return;
}

#define IS_CONSTANT(T) (TREE_CODE(T) == INTEGER_CST || TREE_CODE(T) == STRING_CST || TREE_CODE(T) == REAL_CST)
////////////////////
void tree_handler(tree t, unsigned int n_idx) {

	enum tree_code tc;

	if(t == NULL) {
		fprintf(stderr, "leaflitter: tree_handler() - NULL tree\n");
		return;
	}
	// Sanity checking on tree code value
	if((tc = TREE_CODE(t)) >= MAX_TREE_CODES) {
		fprintf(stderr, "leaflitter: tree_handler() - Bad tree code: %d\n",tc);
		return;
	}
	// Make sure we have a definition in the tree field table
	if(FieldTable[tc].code != tc) {
		fprintf(stderr, "leaflitter: tree_handler() - FieldTable row %d holds %s, expected %s\n", tc,
				get_tree_code_name(FieldTable[tc].code), get_tree_code_name(tc));
		return;
	}

	if(DumpOpts & OPT_show_address)
		fprintf(DumpStream, "[%u] %p \t%-20s",n_idx,t, get_tree_code_name(tc));
	else 
		fprintf(DumpStream, "[%u] %-22s",n_idx, get_tree_code_name(tc));

	tree	next;
	char    vbuff[32];

	// Get the pointer to the start of the field array for less complicated access
	struct generic_field_info *FH = &FieldTable[tc].fields[0];

	// Scan through the field definitions and print ones which have plain values
	// which do not need deeper inspection
	for(int i=0; i < 12 && FH->type != FT_invalid; FH++, i++) {

		switch(FH->type) {
			case FT_bool:
				fprintf(DumpStream, "%s: %c\t",FH->label, FH->get_bool(t) ? 'T' : 'F');
				break;

			case FT_int:
				fprintf(DumpStream, "%s: %d\t",FH->label, FH->get_int(t));
				break;

			case FT_wideint:
				fprintf(DumpStream, "%s: ",FH->label);
				print_dec(FH->get_wideint(t), DumpStream, TYPE_SIGN(TREE_TYPE(t)));
				fprintf(DumpStream, "\t");
				break;

			case FT_cptr:
				fprintf(DumpStream, "%s: \"%s\"\t", FH->label, FH->get_char_ptr(t));
				break;

			case FT_cstr: {
				struct cstr_obj cstr = FH->get_cstr(t);
				fprintf(DumpStream, "%s: \"%s\"\t", FH->label,
					printable_cstr(cstr) ? cstr.cptr : get_cstr_bytes(cstr));
				break;
				}

			case FT_rptr:
				real_to_decimal(vbuff, FH->get_real_ptr(t), sizeof(vbuff), 0, 1);
				fprintf(DumpStream, "%s: %s\t", FH->label, vbuff);
				break;

			case FT_sloc:
				if(!(DumpOpts & OPT_no_locations))
					fprintf(DumpStream, "%s: %s\t",FH->label,location_to_str(FH->get_location(t)));
				break;

			case FT_tree:
			case FT_list:
				break;
		}
	}

	void *ptr;

	// Reset the table field array pointer
	FH = &FieldTable[tc].fields[0];

	// Scan through field definitions and print ones which have tree references 
	for(int i=0; i < 12 && (FH->type != FT_invalid); FH++, i++) {

		// A single tree reference
		if(FH->type == FT_tree) {
			// Are we processing a function?
			if(FH->get_tree == m_decl_saved_tree) {
				// Should we skip the function body?
				if(DumpOpts & OPT_no_func_bodies)
					continue;

				// Has the function definition been completed?
				tree init = DECL_INITIAL(t);
				if(!init || init == error_mark_node)
					continue;

				// Are we filtering functions?
				if((DumpOpts & OPT_function) && !wanted_function(t)) 
					continue;
			}
			
			if(next = FH->get_tree(t)) {
				fprintf(DumpStream, "%s: [%u]",FH->label, enqueue_node(next,false));
				
				// Resolve identifiers and names?
				if((DumpOpts & OPT_resolve_names) && (TREE_CODE(next) == IDENTIFIER_NODE)) {
					fprintf(DumpStream, "(%s)", IDENTIFIER_POINTER(next));
				} // Resolve types?	
				else if((DumpOpts & OPT_resolve_types) && TYPE_P(next)){
					if(tree id = TYPE_IDENTIFIER(next)) 
						fprintf(DumpStream, "(%s)", IDENTIFIER_POINTER(id));
				} // Resolve constants?
				else if((DumpOpts & OPT_resolve_consts) && IS_CONSTANT(next)) {
					if((TREE_CODE(next) == STRING_CST)) {
						if(printable_cstr(h_get_cstr(next)))
							fprintf(DumpStream,"(\"%s\")", TREE_STRING_POINTER(next));
					}
					else {
						print_numeric_const(next);				}
					}

				fputc('\t',DumpStream);
			}
		} // A list of tree references
		else if(FH->type == FT_list) {

			// Get list from field handler
			vec<void *> *list = FH->get_list(t);

			// Constructors have index and value tree references 
			if(tc == CONSTRUCTOR) {
				for(int n=0; n < list->length(); n++) {
					struct ctor_element *cte = (struct ctor_element *)(*list)[n];

					if(cte->t_idx) {
						fprintf(DumpStream, "[%u]: [%u]\t", enqueue_node(cte->t_idx,false), 
									       enqueue_node(cte->t_val,false));
					}
					else {
						fprintf(DumpStream, "[-]: [%u]\t", enqueue_node(cte->t_val,false));
					}
					delete(cte);
				}
			}
			else { // Enqueue nodes in the list, print reference indices
				for(int n=0; n < list->length(); n++) 
					fprintf(DumpStream, " [%u]:(%s)", enqueue_node((tree)(*list)[n],false),
						   get_tree_code_name(TREE_CODE((tree)(*list)[n])));
			}
			list->release();
			delete(list);
		}
	}

	fprintf(DumpStream, "\n");

	return;
}

////////////////////
void setup_tree_queue() {
	// initialize queue
	TreeQueue.sptree = splay_tree_new(splay_tree_compare_pointers, 0, &free_spt_val);
	TreeQueue.index  = 0;
	TreeQueue.head   = 0;

	return;
}

////////////////////
// This is our plain GENERIC dumper function which is called by
// our callback handler.
void generic_dumper(tree t) {

	if(!t)
		return;

	if(!TreeQueue.sptree)
		setup_tree_queue();

	// Queue the root node for the callback
	enqueue_node(t, true);

	// Special type handling for previously incomplete variants
	if(TYPE_P(t) && COMPLETE_TYPE_P(t)) {
		for(tree v = TYPE_MAIN_VARIANT(t); v; v = TYPE_NEXT_VARIANT(v)) {

			if(v == t || !COMPLETE_TYPE_P(v))
				continue;

			splay_tree_node spt_node = splay_tree_lookup(TreeQueue.sptree, (splay_tree_key)v);

			if(!spt_node)
				continue;

			struct ast_queue_item *qd_node = (struct ast_queue_item *)spt_node->value;

			if(qd_node->is_incomplete)
				TreeQueue.n_fifo.safe_push(qd_node);
		}
	}
	
	struct ast_queue_item *item;

	// Dequeue whatever nodes we have and send them to tree_handler()
	while(item = dequeue_node(&TreeQueue)) {
		// Track type completion 
		if(TYPE_P(item->t)) 
			item->is_incomplete = !COMPLETE_TYPE_P(item->t);
		
	        tree_handler(item->t, item->idx);
	}

	return;
}
