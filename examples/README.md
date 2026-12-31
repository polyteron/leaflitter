# leaflitter examples

Build leaflitter, then run `sh run.sh` here to write the `.dump` files again. The ones included came from GCC 14.3.1.

A line such as `<1> FINISH_TYPE` is a callback event. The nodes dumped for it are listed below it. Only the lines
which matter are shown here, so see the `.dump` files for the rest.

## 01-const: incomplete types

```c
struct item;
const struct item *head;
struct item { int value; };
```

```
<1> FINISH_TYPE  record_type  id: item  complete=0  loc=01-const.c:1:8
[0] record_type           align: 8  loc: 01-const.c:1:8  name: [1](item)

<3> FINISH_DECL  var_decl  id: head  loc=01-const.c:2:20
[4] pointer_type          align: 64  size: [5](64)  deref_type: [6](item)
[6] record_type           align: 8  loc: (none)  name: [1](item)

<4> FINISH_DECL  field_decl  id: value  loc=01-const.c:3:19

<5> FINISH_TYPE  record_type  id: item  complete=1  loc=01-const.c:3:8
[0] record_type           align: 32  loc: 01-const.c:3:8  name: [1](item)  size: [12](32)  fields: [13]
[6] record_type           align: 32  loc: (none)  name: [1](item)  size: [12](32)  fields: [13]
```

- At `<1>` the type is incomplete, so it has no size or fields.
- `const struct item` is a separate node, `[6]`, and leaflitter finds no location for it.
- At `<4>` the field is reported before the struct is complete, so leaflitter skips it. It is dumped as `[13]` after `<5>`.
- At `<5>` GCC only reports `[0]`. leaflitter dumps `[6]` again because it was incomplete the first time.

## 02-extern: one variable, two declarations

```c
extern int count;
int count = 4;
int *p = &count;
```

```
<1> FINISH_DECL  var_decl  id: count  loc=02-extern.c:1:12
[0] var_decl              loc: 02-extern.c:1:12  is_extern: T  is_public: T  is_used: F  name: [1](count)  type: [2](int)

<2> FINISH_DECL  var_decl  id: count  loc=02-extern.c:2:5
[0] var_decl              loc: 02-extern.c:2:5  is_extern: F  is_public: T  is_used: F  name: [1](count)  type: [2](int)  initial: [13](4)

<3> FINISH_DECL  var_decl  id: p  loc=02-extern.c:3:6
[17] addr_expr            loc: 02-extern.c:3:0  type: [16]  operand: [0]
```

- Both declarations are the same node, `[0]`. By `<2>` its location, `is_extern` and `initial` have changed.
- A node reported by an event is always dumped again. A node which is only referenced, like `[0]` at `<3>`, is not.

## 03-body: when the function body is ready

```c
int twice(int x)
{
    int y = x + x;
    return y;
}
```

```
<1> FINISH_DECL  parm_decl  id: x  loc=03-body.c:1:15
<BEGIN FUNCTION twice>

<2> FINISH_DECL  var_decl  id: y  loc=03-body.c:3:9
[13] var_decl             loc: 03-body.c:3:9  is_extern: F  is_public: F  is_used: F  name: [14](y)  type: [2](int)  scope: [15]  initial: [16]
[15] function_decl        loc: 03-body.c:1:5  is_extern: F  is_public: T  name: [17](twice)  type: [18]  args: [0]  result: [19]
[16] mult_expr            loc: 03-body.c:3:0  type: [2](int)  A: [0]  B: [20](2)

<3> PRE_GENERICIZE  function_decl  id: twice  loc=03-body.c:1:5
[15] function_decl        loc: 03-body.c:1:5  is_extern: F  is_public: T  name: [17](twice)  type: [18]  args: [0]  result: [19]  body: [26]
<END FUNCTION twice>
```

- Parameters are reported before the function starts, and locals while it is still being parsed.
- At `<2>` the function can already be reached through the scope of `y`, but it has no body yet. The body is there at `<3>`.
- `x + x` is already `x * 2` by the time we see it.

## 04-nested: nested functions

```c
int outer(int x)
{
    int nested(int y) { return x + y; }
    return nested(2);
}
```

```
<BEGIN FUNCTION outer>
<BEGIN FUNCTION nested>
<END FUNCTION nested>

<3> PRE_GENERICIZE  function_decl  id: outer  loc=04-nested.c:1:5
[15] function_decl        loc: 04-nested.c:1:5  is_extern: F  is_public: T  name: [16](outer)  type: [17]  args: [0]  result: [18]  body: [24]
[24] bind_expr            loc: 04-nested.c:2:0  type: [21](void)  declarations: [25]  scope: [26]
[25] function_decl        loc: 04-nested.c:3:9  is_extern: F  is_public: F  name: [27](nested)  type: [17]  args: [13]  scope: [15]  result: [28]  body: [29]
<END FUNCTION outer>
```

- `nested` is parsed first, but it never gets a `PRE_GENERICIZE` event.
- It is dumped as `[25]`, one of the declarations inside `outer`.
