# leaflitter

## Introduction

Leaflitter is an example plugin for accessing GENERIC tree nodes. It duplicates much of the output
functionality from the GCC option `-fdump-tree-original-raw`, which is handled by `tree-dump.cc`.

**IF YOU ARE HERE, YOU ARE MOST LIKELY TRYING TO FIGURE OUT HOW TO NAVIGATE THE GCC GENERIC TREE**

If you've spent any amount of time working with GCC, most of the learning comes from reading the source code.
And while `tree-dump.cc` is a good example of how some of the front-end is managed, it's not well suited
to learning or understanding it. Therefore, I developed a plugin to demonstrate accessing information
in the GENERIC tree as plainly as possible for others to follow.

## What it looks like

```
$ cat answer.c
int answer(void) { return 42; }

$ gcc -fplugin=./leaflitter.so -fplugin-arg-leaflitter-dump=func \
      -fplugin-arg-leaflitter-resolve=all -c answer.c
[0] function_decl         is_extern: F  is_public: T  name: [1](answer)  type: [2]  result: [3]  body: [4]
[4] bind_expr             type: [7](void)  scope: [8]
[8] return_expr           type: [7](void)  ret_expr: [14]
[14] modify_expr          type: [5](int)  A: [3]  B: [18](42)
[18] integer_cst          value: 42  type: [5](int)
```

This is trimmed down to the nodes which lead from the function to the 42, without their source locations.
The number in brackets at the start of a line is the node's index. The same number anywhere else is a reference
to that node, so you can follow the function's `body: [4]` down to the constant. The text in parentheses comes
from the `resolve` option.

## When should I use this plugin

If you are interested in extracting information from GCC's GENERIC tree structures which is not
exposed via `-fdump-tree-original-raw`, or want to limit some of the verbosity of the information from such a dump.
This is also a good place to learn how to begin working with the front-end, without the steep initial
learning cost.

Treat it as a starting point to modify. Don't expect to parse the text output of the plugin into something usable.
If you want the information in a different format (something like JSON), you should make an effort to re-write the output
mechanism into something suitable. That said, you should also know that, the way GCC is designed,
it is not necessarily well suited to that task, and you might be better served looking into LLVM
and libclang. LLVM uses a modular design precisely for that reason, and once you manage to
familiarize yourself with it, it is not overly difficult to work with.

## Building and running

You need the GCC plugin headers for the compiler you build with.

```
make
gcc -fplugin=./leaflitter.so -fplugin-arg-leaflitter-dump=func -fplugin-arg-leaflitter-resolve=all -c test.c
```

Options are given as `-fplugin-arg-leaflitter-<option>[=<value>]`:

```
dump=<all|none|decl,type,func>    Select callbacks which initiate tree dumps (default: all)
     all                          Enable all tree dumps (default)
     none                         Disable tree dumps
     decl                         Declaration completion (PLUGIN_FINISH_DECL)
     type                         Type completion (PLUGIN_FINISH_TYPE)
     func                         Function definition (PLUGIN_PRE_GENERICIZE)

resolve=<all|names,types,consts>  Annotate node references with resolved values
     names                        Resolve identifier references to names
     types                        Resolve type references to type names
     consts                       Resolve constant references to their values

mark=<all|include,func,tu>        Insert delimiters in the dump output
     include                      Mark file inclusion events
     func                         Mark the beginning and end of functions
     tu                           Mark the beginning and end of translation units

no-func-bodies                    Suppress traversal of function bodies
no-locations                      Suppress source location information
address                           Display node memory addresses
trace                             Display callback names and invocation sequence numbers
events-only                       Display callback events without dumping trees

function=<name>                   Restrict function dumps to the named function
output=<filename>                 Write dump output to a file (default: stderr)
help                              Display this help information
```

All options other than `dump=all` are disabled by default.

## Limitations

- This plugin only supports the C front-end.
- The field table follows the tree codes in GCC 14.3.1. If a row doesn't line up with the GCC version you
  build for, `tree_handler()` prints an error for that node and skips it. Building for another
  version means re-ordering the field table to be in line with GCC's current definitions.
- Unpopulated tree nodes with no defined field handlers will simply output the tree node name.
- Many nodes have more fields than the ones I defined. I chose the ones which I felt were most relevant.

## The process of accessing the GENERIC tree from the GCC front-end

There are 3 main callback events which are of interest to us:

| Event | When it is called |
|---|---|
| `PLUGIN_FINISH_TYPE` | Whenever we finish parsing a type. |
| `PLUGIN_FINISH_DECL` | Whenever we finish parsing a declaration. |
| `PLUGIN_PRE_GENERICIZE` | After we finish parsing a function body, before the first lowering pass. |

Let's start in reverse order.

**`PLUGIN_PRE_GENERICIZE`** is called right after a function has been parsed. Each function in GCC is lowered to
GIMPLE after this, and so this is the only place we can access the GENERIC tree
before lowering. From this perspective we only have access to other aspects of the tree which can
be referenced by the function (other types and declarations). So often, the first function definition
might be the first time your code will see many of the declarations from included header files.

**`PLUGIN_FINISH_TYPE`** is called after we finish parsing a type. This does not guarantee that the type is COMPLETE.
Therefore if you access an incomplete type, and it is later defined, you will be required to revisit it
after if you want the complete definition.

**`PLUGIN_FINISH_DECL`** is called after we finish adding a declaration. It has the same problem with incomplete types.
Also, don't expect to find source locations directly on user-defined tag types such as struct, union or enum.
You have to go through `TYPE_STUB_DECL()` to get them (see [Things to know](#things-to-know)).

If we only use `PLUGIN_PRE_GENERICIZE` we might miss information defined in the headers but not referenced. That is
normally not a problem, but it doesn't mean that the information is irrelevant. So if we want all this information
we must use both `PLUGIN_FINISH_DECL` and `PLUGIN_FINISH_TYPE` to be thorough. However, this makes dealing with
the information notoriously problematic, as we are potentially getting duplicate callback events for the same
items as well as receiving them out of order. Tracking incomplete types and such becomes a problem quickly, and so
that will need to be properly managed.

## About leaflitter's design

I am making no claim here that this design is either better or more efficient than the dumper
feature which is already implemented. It is, however, much easier to learn from.

Everything is driven by a single lookup table with one row for each TREE CODE. A row lists the fields
of interest for that tree node, and each field has a label, a type, and a handler which retrieves it.

If you are new to developing for GCC, I suggest referencing the
[online documentation](https://gcc.gnu.org/onlinedocs/gccint/) for a more detailed understanding.

But, for a short introduction you need only to understand that GCC uses a type `tree` to manage
all the nodes. The GCC tree interface layer is mostly defined by a series of macros which extract information
from each tree node. Many of these can be found in `tree.h` in the GCC source tree. The problem is that it
is not always clear where they apply and what they return. This is simplified in leaflitter because the macros
are wrapped in functions of the same name:

```c
int             m_tree_string_length(tree t)    { return TREE_STRING_LENGTH(t); }
const char *    m_tree_string_pointer(tree t)   { return TREE_STRING_POINTER(t); }
real_value *    m_tree_real_cst_ptr(tree t)     { return TREE_REAL_CST_PTR(t); }
tree            m_tree_realpart(tree t)         { return TREE_REALPART(t); }
tree            m_tree_imagpart(tree t)         { return TREE_IMAGPART(t); }
```

Each of these functions is then referenced as a callback for handling the associated tree node, as
defined in our `generic_field_table`. And so, finding out which fields are available and how to access
them is just a simple table lookup in the leaflitter source code.

The field table is set up for direct indexing by GCC TREE_CODEs. Each row contains an array
of field entries, which contain a label for the data, a return type definition and a union
of field handler callbacks related to the wrapped macros above.

```c
// our field table entry for assigning field handlers for nodes
struct generic_field_table {
        enum tree_code  code;
        struct generic_field_info fields[12];
};

struct generic_field_info {
        const char              *label;
        enum field_ret_type     type;

        // GENERIC field handler callbacks
        // which return the related type
        union {
                fh_tree         get_tree;
                fh_bool         get_bool;
                fh_int          get_int;
                fh_polyint      get_polyint;
                fh_wideint      get_wideint;
                fh_location     get_location;
                fh_char_ptr     get_char_ptr;
                fh_cstr         get_cstr;
                fh_real_ptr     get_real_ptr;
                fh_list         get_list;
        };
};
```

We then use a series of macros to simplify construction of the table:

```c
//                  Field text label, Field data type,    Field handler ptr union <-> typecast
#define FH_TREE(N,H)    { .label = N, .type = FT_tree,   .get_tree     = (fh_tree)H     }
#define FH_BOOL(N,H)    { .label = N, .type = FT_bool,   .get_bool     = (fh_bool)H     }
#define FH_SINT(N,H)    { .label = N, .type = FT_int,    .get_int      = (fh_int)H      }
```

This allows for a very plainly written table, as in the example entry below for `INTEGER_TYPE`:

```c
{INTEGER_TYPE,          { FH_TREE("name",       &m_type_name),
                          FH_TREE("min",        &m_type_min_value),
                          FH_TREE("max",        &m_type_max_value),
                          FH_BOOL("unsigned",   &m_type_unsigned),
                          FH_SINT("align",      &m_type_align),
                          FH_TREE("size",       &m_type_size) }},
```

Which prints:

```
[2] integer_type          unsigned: F  align: 32  name: [3]  min: [4](-2147483648)  max: [5](2147483647)  size: [6](32)
```

This design makes it almost trivial to maintain, modify, or extend the tables.

### Adding a field

Add a line to the row. `INTEGER_TYPE` doesn't show its precision, but `m_type_precision()` is already there, so
this is the only change it takes:

```c
FH_SINT("precision",	&m_type_precision),
```

Before and after, for `int`:

```
[2] integer_type          unsigned: F  align: 32  name: [3]  ...
[2] integer_type          unsigned: F  align: 32  precision: 32  name: [3]  ...
```

If there is no function for the macro you want, write one first. A row holds up to 12 fields.

### How a node gets dumped

leaflitter uses a single callback for managing all three events: `dumptree_callback()`. To track which callback
we are processing, we pass a pointer to an entry in `EventTable[]` as the GCC `*user_data` argument. Each entry
holds the code and name of one event (`EVENT_FINISH_TYPE`, `EVENT_FINISH_DECL` or `EVENT_PRE_GENERICIZE`).
`dumptree_callback()` does limited option handling to filter certain information and calls `generic_dumper()`,
which is our entry point for actually dealing with tree nodes from these events.

`generic_dumper()`'s primary purpose is to enqueue the root node and then run the dequeue loop,
which will call `tree_handler()` to process each tree node from the queue. If the root node is a completed type,
it also re-queues any variants of that type which were dumped while they were still incomplete.

`tree_handler()` is the workhorse of leaflitter. For each node we process, we look up the entry in
our `generic_field_table`, `FieldTable[]`. Then, for every field which is defined in our table, we dump
any of the information which does not require further recursion into the tree in our first loop.
The second loop finds all other references, enqueues the referenced tree nodes and gets back an index
number for each, which we use to reference the node when it is later dumped by `tree_handler()`.

The queue itself is a GCC `vec` used as a FIFO. Alongside it, a GCC splay tree records every node we have
already seen and its index, so that referencing a node again does not queue it again.

## Things to know

### NO TYPE DECLARATIONS FOR STRUCTS, UNIONS, OR ENUMS

GCC treats elaborated types differently than others. If you want the declaration you can use
`TYPE_STUB_DECL()` for GCC to provide you with an artificial declaration you can use to retrieve
the source location.

### FINISH_DECL != FINISHED DEFINITION

`FIELD_DECL` is a good example. You will receive an event for a field declaration being finished, but those are
entirely separate from the RECORD they are defining. Therefore, referencing certain information from
a field at this point will yield incomplete information until the parent type definition is completed.

We route around these in `dumptree_callback()` with the following logic:

```c
if(ll_event->code == EVENT_FINISH_DECL && TREE_CODE(t) == FIELD_DECL)
	return;
```

Which says plainly: if this is the FINISH_DECL callback and the tree node is a `FIELD_DECL`, we don't care.

### TREE_USED / is_used

This flag is set whenever an expression involving the variable is parsed. Therefore, you cannot rely on
it to be accurate until the scope associated with it has finished parsing. `dump=all` or `dump=decl` will
dump the nodes early, before this field is set, whereas with `dump=func` it will already be set for the
function's local variables by the time GCC calls our `PLUGIN_PRE_GENERICIZE` handler.

### NESTED FUNCTIONS DON'T GET THEIR OWN PRE_GENERICIZE

If you use GCC's nested functions, only the outer function gets a `PLUGIN_PRE_GENERICIZE` event. The nested
function and its body are dumped along with the outer one. This also means that `function=<name>` will not
dump a nested function.

### TREE NODES YOU'VE REFERENCED AREN'T SAFE FROM GCC'S GARBAGE COLLECTOR

You can dump nodes whenever you can access them, but more than likely you might have to hold on to
some for a while. Keeping these references means interacting with the
[GGC](https://gcc.gnu.org/onlinedocs/gccint/User-GC.html) (GCC garbage collector).

The C parser will call the garbage collector between external declarations, which will then conditionally
reclaim memory based on allocation thresholds. These happen between the `PLUGIN_GGC_START` and `PLUGIN_GGC_END`
events, which notify the user before and after the garbage collector runs.

A third callback for the garbage collector, `PLUGIN_GGC_MARKING`, is the one of interest to us.

The sequence of these is roughly as follows:

```c
invoke_plugin_callbacks(PLUGIN_GGC_START, NULL);

clear_marks();
ggc_mark_roots();
	invoke_plugin_callbacks(PLUGIN_GGC_MARKING, NULL); // called at the END of ggc_mark_roots()

sweep_pages();

invoke_plugin_callbacks(PLUGIN_GGC_END, NULL);
```

After GGC has marked all the root nodes it wants to keep, it calls the event handler for `PLUGIN_GGC_MARKING`
and allows the user to inspect whatever structures it has marked, or left unmarked (for GC). At this point
we can explicitly mark these nodes if we desire to keep them before the collector reclaims them.

Our splay tree is keyed on the address of each node, so if a node is reclaimed and its address reused, we would
(at best) mistake the new node for the old one. To prevent that, `prune_tree_queue()` drops the entries for
unmarked nodes before the collector reclaims them.

## Examples

[`examples/`](examples/) has four small C files and what leaflitter prints for each of them, with notes on what to look for.
They show how types, declarations and function bodies change between events.

## Agents

This plugin was developed in February 2022, before LLMs were significant. I have used them to review the code, make minimal changes,
reorganize the field table to keep up to date with the current GCC tree node list, write the examples and edit this README.
I would NOT trust an LLM to do any of the development even as of Dec. 2026. My personal experience is that
they are not capable of understanding or modeling all the intricacies of a compiler's design.
