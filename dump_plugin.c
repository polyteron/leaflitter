// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Polyteron 

#include "gcc-plugin.h"
#include "plugin-version.h"
#include "tree.h"
#include "c-tree.h"
#include "tree-dump.h"

#include <stdio.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <signal.h>

#include "dumper.h"

int plugin_is_GPL_compatible;

#define PLUGIN_NAME "leaflitter"
#define PLUGIN_VERSION_TEXT "0.50"
//////

const char * plugin_version_text = PLUGIN_VERSION_TEXT; 

////////////////////
struct plugin_info	plugin_details = {
	.version = PLUGIN_VERSION_TEXT,
	.help = "\n"
        "LeafLitter - Dump GENERIC tree information\n"
        "\n"
        "   Usage: gcc -fplugin=/path/to/leaflitter.so [options] <source>\n"
        "\n"
        "   Options: -fplugin-arg-leaflitter-<option>[=<value>]\n"
        "\n"
        "   dump=<all|none|decl,type,func>    Select callbacks which initiate tree dumps (default: all)\n"
	"	 all			      Enable all tree dumps(default)\n"
	"	 none			      Disable tree dumps\n"
        "        decl                         Declaration completion (PLUGIN_FINISH_DECL)\n"
        "        type                         Type completion (PLUGIN_FINISH_TYPE)\n"
        "        func                         Function definition (PLUGIN_PRE_GENERICIZE)\n"
        "\n"
        "   resolve=<all|names,types,consts>  Annotate node references with resolved values\n"
        "        names                        Resolve identifier references to names\n"
        "        types                        Resolve type references to type names\n"
        "        consts                       Resolve constant references to their values\n"
        "\n"
        "   mark=<all|include,func,tu>        Insert delimiters in the dump output\n"
        "        include                      Mark file inclusion events\n" 
        "        func                         Mark the beginning and end of functions\n"
        "        tu                           Mark the beginning and end of translation units\n"
        "\n"
        "    no-func-bodies                   Suppress traversal of function bodies\n"
        "    no-locations                     Suppress source location information\n"
        "    address                          Display node memory addresses\n"
        "    trace                            Display callback names and invocation sequence numbers\n"
        "    events-only                      Display callback events without dumping trees\n"
        "\n"
        "    function=<name>                  Restrict function dumps to the named function\n"
        "    output=<filename>                Write dump output to a file (default: stderr)\n"
        "    help                             Display this help information\n"
        "\n"
        "    All options other than dump=all are disabled by default.\n"
	"\n"
};

/////////
enum option_type {
	OPT_TYPE_none,
	OPT_TYPE_bool,
	OPT_TYPE_value,
	OPT_TYPE_list
};
/////////
struct optarg_entry {
       const char *name;
       int flag;
};

/////////
struct options_entry {
       const char *name;
       enum option_type type;
       int flag;
       union {
		const struct optarg_entry *optarg_table;
		const char **opt_value;
       };
};

/////////
static const struct optarg_entry dump_optarg_table[] = {
	{ "none",	OPT_none       },
        { "all",	OPT_dump_all   },
        { "decl",	OPT_dump_decls },
        { "type",	OPT_dump_types },
        { "func",	OPT_dump_funcs },
        { NULL,  	OPT_none }
};

/////////
static const struct optarg_entry resolve_optarg_table[] = {
	{ "all",	OPT_resolve_all    },
	{ "names",	OPT_resolve_names  },
	{ "types",	OPT_resolve_types  },
	{ "consts",	OPT_resolve_consts },
	{ NULL,		OPT_none }
};

/////////
static const struct optarg_entry mark_optarg_table[] = {
	{ "all",	OPT_mark_all	 },
	{ "include",	OPT_mark_include },
	{ "func",	OPT_mark_func	 },
	{ "tu",		OPT_mark_tu	 },
        { NULL, 	OPT_none }
};

/////////
static const char *opt_dump_function = NULL;
static const char *opt_output_file   = NULL;

/////////
static const struct options_entry options_table[] = {
	{ "output",	    OPT_TYPE_value, OPT_output,		 {.opt_value = &opt_output_file}   }, 
	{ "function",	    OPT_TYPE_value, OPT_function,	 {.opt_value = &opt_dump_function} }, 
	{ "events-only",    OPT_TYPE_bool,  OPT_events_only | OPT_trace_callbacks, NULL },
        { "no-func-bodies", OPT_TYPE_bool,  OPT_no_func_bodies,  NULL },
        { "no-locations",   OPT_TYPE_bool,  OPT_no_locations,    NULL },
	{ "address",        OPT_TYPE_bool,  OPT_show_address,    NULL },
        { "trace",          OPT_TYPE_bool,  OPT_trace_callbacks, NULL },
        { "dump",           OPT_TYPE_list,  OPT_none,            dump_optarg_table    },
        { "resolve",        OPT_TYPE_list,  OPT_none,            resolve_optarg_table },
        { "mark",           OPT_TYPE_list,  OPT_none,            mark_optarg_table    },
	{ "help",	    OPT_TYPE_bool,  OPT_show_help,	 NULL },
        { NULL,             OPT_TYPE_none,  OPT_none,            NULL }
};

//////////
FILE   *DumpStream = stderr;

////////////////////
int  parse_option_list(const char *label, const char *value, const struct optarg_entry *opt_table) {

	if(!value || !*value) {
		fprintf(stderr, "leaflitter: option value was empty or null for %s\n",label);
		return -1;
	}

	char  *optarg_str = xstrdup(value);

	char *opt_list_arg[4] = {};
	char *ptr = optarg_str;

	unsigned int n=0;

	while(ptr) {
		// Don't allow more than 4 flag names in list
		if(n < 4) {
			opt_list_arg[n++] = strsep(&ptr,",");
		}
		else {
			fprintf(stderr, "leaflitter: Bad number of options for %s\n",label);
			free(optarg_str);
			return -1;
		}
	}

	int flags = 0;

	// Go through out table of saved optarg pointers
	for(unsigned int i=0; i < n; i++) {
		int found = 0;
		// Search the option table for the flag which matches
		for(int j=0; opt_table[j].name && !found; j++) {
			if(!strcmp(opt_list_arg[i], opt_table[j].name)) {
				flags |= opt_table[j].flag;	
				found = 1;

				if(opt_table[j].flag == OPT_none && n>1) 
					fprintf(stderr, "leaflitter: Warning - option '%s' argument 'none' has no effect\n",label);
			}
		}

		if(!found) {
			fprintf(stderr, "leaflitter: Bad option '%s' for %s\n", opt_list_arg[i], label);	
			free(optarg_str);
			return -1;
		}
	}

	free(optarg_str);

	return flags;
}

////////////////////
int plugin_parse_args(struct plugin_name_args *plugin_info) {

	int option_flags = OPT_dump_all;

	for(int i=0; i < plugin_info->argc; i++) {
		const char *key   = plugin_info->argv[i].key;
	        const char *value = plugin_info->argv[i].value;
	
		int found=0;
		for(int j=0; options_table[j].name; j++)  {

			if(!strcmp(options_table[j].name, key)) { 
				int result = 0;
				// If this option processing optarg lists
				if(options_table[j].type == OPT_TYPE_bool) {
					if(value) {
						fprintf(stderr, "%s: option '%s' takes no optarg\n", 
								 plugin_info->base_name,key);
						return -1;
					}
					option_flags |= options_table[j].flag;
				}
				else if(options_table[j].type == OPT_TYPE_value) {
					if(!value || !*value) {
						fprintf(stderr, "%s: option '%s' missing optarg\n", 
								 plugin_info->base_name, key);
						return -1;
					}

					*options_table[j].opt_value = value;
					option_flags |= options_table[j].flag;
				}
				else if(options_table[j].type == OPT_TYPE_list) {
					// If set options for dump, clear the default;
					if(options_table[j].optarg_table == dump_optarg_table) 
						option_flags &= ~OPT_dump_all;
					
					result = parse_option_list(key,value,options_table[j].optarg_table);
					if(result < 0) 
						return -1;

					option_flags |= result;
				}

				found = 1;
				break;
			}
		}
		if(!found) {
			fprintf(stderr, "leaflitter: Bad option '%s'\n", key);
			return -1;
		}
	}

	return option_flags;
}

//////////////////////////////////////////////////////////////////////////
// Plugin callbacks

//////////////////////////////////////
// These two structs copied from events.h and common.h
struct st_event_log {
        unsigned long   n       : 56,
                        e_code  : 8;
};
struct exloc_range {
        expanded_location start, end;
        location_t        l_start,l_end;
};


////////////////////
void dumptree_brief(char *text, tree t, struct exloc_range *rng) {

	char l_str[512];
	const char *tc_name, *name;
	expanded_location xloc;

	tc_name = get_tree_code_name(TREE_CODE(t));

	l_str[0] = '\0';

	// declaration
	if(DECL_P(t)) {
		xloc = expand_location(DECL_SOURCE_LOCATION(t));
		if(xloc.file) {
			snprintf(l_str,512, "%s - %d:%d", xloc.file, xloc.line, xloc.column);
		}

		if(DECL_NAME(t)) {
			if(TREE_CODE(DECL_NAME(t)) == IDENTIFIER_NODE) {
				name = IDENTIFIER_POINTER(DECL_NAME(t));
			}
		}
		else {
			name = "(anonymous)";
		}
	}
	// type
	else {

		if(TYPE_NAME(t)) {
			if(TREE_CODE(TYPE_NAME(t)) == IDENTIFIER_NODE) {
				name = IDENTIFIER_POINTER(TYPE_NAME(t));
			}
		}
		else {
			name = "(anonymous)";
		}

		if(rng) {
			snprintf(l_str,512, "%s - %d:%d -> %d:%d", rng->start.file, rng->start.line, rng->start.column,
								 rng->end.line, rng->end.column);
		}
	}


	return;
}

location_t *tloc;
struct exloc_range loc;

const char *p_event_str[] = {"PRE_GENERICIZE","FINISH_DECL","FINISH_TYPE"};

////////////////////
static void dumptree_brief_callback(void *gcc_data, void *user_data) {

	register long rsp asm ("rsp");
	register long r14 asm ("r14");

	if(user_data == p_event_str[2]) {
		// Parse start can be found at this location (gcc 11.2, gentoo build)
		tloc = (location_t *) ((TREE_CODE((tree)gcc_data) == ENUMERAL_TYPE) ? rsp + 0x23 * 4 : rsp + 0x28 * 4);
		loc.l_start = *tloc;
		loc.start = expand_location(*tloc);
		
		// Parse range end found here
		tloc = (location_t *)(r14 + 12);
		loc.l_end = *tloc;
		loc.end = expand_location(*tloc);

		dumptree_brief((char *)user_data, (tree)gcc_data, &loc);
	}
	else {
		dumptree_brief((char *)user_data, (tree)gcc_data, NULL);
	}
}

////////////////////
bool wanted_function(tree t) {
	bool result = false;

	if(tree name = DECL_NAME(t)) 
		result = !strcmp(IDENTIFIER_POINTER(name), opt_dump_function);

	return result;
}

//////////
static unsigned int cb_count;

////////////////////
static void dumptree_callback(void *gcc_data, void *user_data) {

	if(DumpOpts & OPT_trace_callbacks) 
		fprintf(DumpStream, "< %s%d >\n",(char *)user_data, ++cb_count);

	if(DumpOpts & OPT_events_only) 
		return;

	tree t = (tree)gcc_data;

	if(!t) 
		return;

	// Do not process field declarations from PLUGIN_FINISH_DECL
	// as they are incomplete
	if(*(char *)user_data == 'D' && TREE_CODE(t) == FIELD_DECL) 
		return;

	if(*(const char *)user_data == 'G') {
		// Skip unwanted functions if we are filtering
		if((DumpOpts & OPT_function) && !wanted_function(t)) 
			return;
	}

	generic_dumper(t);
}
////////////////////
void type_get_loc_callback(void *, void *); 

//////////
struct st_event_log type_event = {0, 'T'}; 

////////////////////
// Whenever an include directorive is processed
static void mark_include_file(void *gcc_data, void *user_data) {
	fprintf(DumpStream, "<FILE %s>\n", (const char *)gcc_data); 
}

static bool tu_open = false;

////////////////////
static void mark_translation_unit_enter(void *, void *) {
	tu_open = true;
        fprintf(DumpStream, "<BEGIN UNIT %s>\n", main_input_filename);
}
////////////////////
static void mark_translation_unit_complete(void *, void *) {
	if(tu_open) {
		fprintf(DumpStream, "<END UNIT %s>\n", main_input_filename);
		tu_open = false;
	}
}

////////////////////
static void mark_function_start(void *gcc_data, void *) {
	tree name = DECL_NAME((tree)gcc_data);
        fprintf(DumpStream, "<BEGIN FUNCTION %s>\n", name ? IDENTIFIER_POINTER(name) : "(anonymous)");
}
////////////////////
static void mark_function_end(void *gcc_data, void *) {
        tree name = DECL_NAME((tree)gcc_data);
        fprintf(DumpStream, "<END FUNCTION %s>\n", name ? IDENTIFIER_POINTER(name) : "(anonymous)");
}

////////////////////
// End of plugin
static void plugin_finish_cleanup(void *gcc_data, void *user_data) { 

	mark_translation_unit_complete(NULL,NULL);

	TreeQueue.n_fifo.release();

	if(TreeQueue.sptree) {
		splay_tree_delete(TreeQueue.sptree);
		TreeQueue.sptree = NULL;
	}

	delete[] dstr_heap;
	dstr_heap = NULL;

	if(DumpStream != stderr)
	        fclose(DumpStream);

	return;
}

////////////////////////////////
// Plugin init & setup ... 
int	DumpOpts; 

////////////////////
int plugin_init (struct plugin_name_args *plugin_info, struct plugin_gcc_version *version) {

	if(!plugin_default_version_check(version, &gcc_version)) {
		fprintf(stderr, "%s: incompatible GCC version\n", plugin_info->base_name);
		return 1;
	}

	int result = plugin_parse_args(plugin_info);

	if(result < 0) {
		fprintf(stderr, "%s: aborting on bad options\n", plugin_info->base_name);
		return 1;
	}
	else if(result & OPT_show_help) {
		fputs(plugin_details.help, stderr);
		return 0;
	}
	else {
		DumpOpts = result;
		if(DumpOpts & OPT_output) {
			if((DumpStream = fopen(opt_output_file, "w")) == NULL) {
				fprintf(stderr,"%s: failed to open output file '%s':%m\n",
							plugin_info->base_name, opt_output_file);
				return 1;
			}
		}
	}


	// finish_Type, finishDecl, pre-Genericize
	const char *event_code[3] = {"T", "D", "G"}; 

	register_callback(plugin_info->base_name, PLUGIN_GGC_MARKING, &prune_tree_queue, NULL);

	// Dump callbacks
	if(DumpOpts & OPT_dump_types) 
		register_callback(plugin_info->base_name, PLUGIN_FINISH_TYPE,	 &dumptree_callback, (void*)event_code[0]); 

	if(DumpOpts & OPT_dump_decls) 
		register_callback(plugin_info->base_name, PLUGIN_FINISH_DECL,	 &dumptree_callback, (void*)event_code[1]); 

	if(DumpOpts & OPT_dump_funcs) 
		register_callback(plugin_info->base_name, PLUGIN_PRE_GENERICIZE, &dumptree_callback, (void*)event_code[2]); 

	// Region marking
	if(DumpOpts & OPT_mark_include) 
		register_callback(plugin_info->base_name, PLUGIN_INCLUDE_FILE, &mark_include_file,0);

	if(DumpOpts & OPT_mark_tu) {
		register_callback(plugin_info->base_name, PLUGIN_START_UNIT,   &mark_translation_unit_enter,0);
		register_callback(plugin_info->base_name, PLUGIN_FINISH_UNIT,  &mark_translation_unit_complete,0);
	}

	if(DumpOpts & OPT_mark_func) {
		register_callback(plugin_info->base_name, PLUGIN_START_PARSE_FUNCTION,   &mark_function_start,0);
		register_callback(plugin_info->base_name, PLUGIN_FINISH_PARSE_FUNCTION,  &mark_function_end,  0);
	}

	// register cleanup function
	register_callback(plugin_info->base_name, PLUGIN_FINISH, &plugin_finish_cleanup, NULL);

	return 0;
}

