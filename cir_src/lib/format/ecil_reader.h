/*
Part of the EDG Compiler Project, under the Apache License v2.0 with LLVM
Exceptions.
See https://edgcpp.org/LICENSE.txt for license information.
SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
*/

/*
ecil_reader.h -- the LLVM-free ECIL stream reader of the CIR library.

Layers (all non-recursive, no exceptions, no RTTI):
  - a_cursor and decode_operand/decode_record: zero-copy tag decoding;
  - the opcode schema (find_opcode_info): names, arities and operand rules
    taken from the ECIL_OPCODES table plus operand specifications;
  - a_stream_reader: a chunked frame splitter, a stream validator
    (preamble, version, feature bits, frame kinds and flags, section and
    bracket rules) and a record driver that calls a_stream_handler.

Strings and byte ranges in an_operand point into the caller's buffer and
are valid only during the callback that receives them.
*/

#ifndef ECIL_READER_H
#define ECIL_READER_H 1

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <map>
#include <vector>

#include "ecil_ids.h"
#include "edg_cir/ecil_format.h"

namespace ecil {

#define ECIL_MAX_ARITY 6

enum class an_error_kind : uint8_t {
  none = 0,
  format,   /* Malformed stream. */
  version   /* Needs a newer reader (or an unsupported major version). */
};  /* an_error_kind */

struct an_error {
  an_error_kind kind;
  std::string   message;
  uint64_t      stream_offset;  /* Byte offset in the stream, best effort. */
  int64_t       frame_index;    /* -1 for the preamble. */

  an_error() : kind(an_error_kind::none), stream_offset(0), frame_index(-1)
    {}
  bool ok() const
    { return kind == an_error_kind::none; }
};  /* an_error */

/* Operand decoding. */

enum class an_operand_kind : uint8_t {
  nil, boolean, uint, sint, f32, f64, fbits, u128, i128, bin, array
};  /* an_operand_kind */

struct an_operand {
  an_operand_kind kind;
  uint8_t         tag;     /* The tag byte as read (for exact re-encoding). */
  uint64_t        u;       /* uint value; boolean 0/1; f32/f64 bit pattern. */
  int64_t         i;       /* sint value. */
  const uint8_t  *data;    /* bin bytes; fbits/u128/i128 bytes; array body. */
  uint32_t        length;  /* bin length; fbits byte count; array body size. */
  uint32_t        count;   /* array element count. */
  bool            all_uint;  /* array: every element passed operand_u64. */
};  /* an_operand */

struct a_cursor {
  const uint8_t *p;
  const uint8_t *end;

  a_cursor(const uint8_t *begin, const uint8_t *limit) : p(begin), end(limit)
    {}
  size_t remaining() const
    { return static_cast<size_t>(end - p); }
};  /* a_cursor */

/* Iterates the (already validated) elements of an array operand. */
struct an_array_reader {
  const uint8_t *p;
  uint32_t       remaining;
};  /* an_array_reader */

bool decode_operand(a_cursor &cursor, an_operand &operand, an_error &error);
/*
Decode one operand at cursor (scalars, bins and flat arrays).  On failure
set error.message and return false.
*/

an_array_reader array_elements(const an_operand &array);
/* Return a reader positioned at the first element of array. */

bool next_array_element(an_array_reader &reader, an_operand &element);
/* Decode the next element; return false at the end. */

bool next_uint_element(an_array_reader &reader, uint64_t &value);
/*
Fast path for an array that passed all_uint: the next element as an unsigned
value (the acceptance rules of operand_u64).  False at the end.
*/

bool operand_u64(const an_operand &operand, uint64_t &value);

bool operand_fits_int_width(const an_operand &operand, uint64_t bits);
/* True if an integer operand is in [-2^(bits-1), 2^bits) (CONST_INT/C_INT
   against the width of its type). */
/* Return true and the value if operand is an integer in [0, 2^64). */

bool operand_i64(const an_operand &operand, int64_t &value);
/* Return true and the value if operand is an integer in the int64 range. */

/* Opcode schema. */

enum class an_operand_class : uint8_t {
  none,      /* Unused slot. */
  id,        /* uint; any value (0 means "none" in an id space). */
  id_or_nil,
  uinteger,
  uinteger_or_nil,
  integer,   /* any integer width and signedness. */
  boolean,   /* false/true or fixuint 0/1. */
  bin,
  array,     /* array of uint. */
  floating,  /* f32, f64 or fbits. */
  flags,     /* uint, no bits outside mask. */
  enumerator,/* uint in [lo, hi]. */
  integer_or_nil, /* integer, or nil (1.1). */
  builtin_id      /* uint that names an entry of ECIL_BUILTINS (1.4). */
};  /* an_operand_class */

struct an_operand_spec {
  an_operand_class cls;
  uint32_t         lo;    /* enumerator: minimum value. */
  uint32_t         mask;  /* flags: allowed bits; enumerator: maximum. */
};  /* an_operand_spec */

enum an_opcode_section : uint8_t {
  eos_header   = 1,  /* HDR_* records: F_HEADER only. */
  eos_type     = 2,  /* Introductions: header and declaration sections. */
  eos_decl     = 4,  /* Declaration section records. */
  eos_meta     = 8,  /* Allowed in the sections of their own list. */
  eos_body     = 16, /* Function body records (inside FUNC_BEGIN..END). */
  eos_const    = 32, /* C_* records: declaration sections and bodies. */
  eos_stmt     = 64, /* With eos_body: a statement record (the rest of the
                        body records are expression records). */
  eos_v1       = 128 /* A C++ (ECIL v1) record. */
};  /* an_opcode_section */

struct an_opcode_info {
  const char       *name;    /* Upper-case spelling, e.g. "TY_INT". */
  uint8_t           value;
  uint8_t           arity;
  uint8_t           section;  /* an_opcode_section bits. */
  uint8_t           min_minor;  /* The ECIL minor that introduced the
                                   record (0 for 1.0 and 1.1 records, which
                                   are not gated). */
  an_operand_spec   operands[ECIL_MAX_ARITY];
};  /* an_opcode_info */

const an_opcode_info *find_opcode_info(uint8_t opcode);
/* Return the schema entry for opcode, or nullptr if it is unassigned. */

struct a_builtin_info {
  uint32_t    id;
  uint8_t     nargs;  /* The exact operand count of the BUILTIN record. */
  uint8_t     minor;  /* The ECIL minor that introduced the id. */
  const char *name;
};  /* a_builtin_info */

const a_builtin_info *find_builtin_info(uint64_t id);
/* Return the ECIL_BUILTINS entry for id, or nullptr if the id is unknown. */

const an_opcode_info *find_opcode_by_name(const std::string &name);
/* Case-insensitive lookup by spelling, or nullptr. */

const char *frame_kind_name(uint8_t kind);
/* "HEADER", "DECLS", ... or nullptr for an extension or unknown kind. */

bool schema_is_consistent(std::string &problem);
/* Self-check: every table arity matches its operand list. */

/* Record decoding. */

struct a_record {
  const uint8_t        *start;
  uint32_t              size;        /* Bytes, including any supp blob. */
  uint8_t               opcode;
  uint8_t               count;       /* Number of operands. */
  an_operand            ops[ECIL_MAX_ARITY];
  const uint8_t        *supp;        /* Supp payload, or nullptr. */
  uint32_t              supp_length;
  uint8_t               supp_tag;
  const an_opcode_info *info;
};  /* a_record */

struct a_decode_context {
  uint16_t stream_minor;   /* Minor version from the preamble. */
  bool     allow_supp;     /* The frame has HAS_SUPP. */
};  /* a_decode_context */

bool decode_record(a_cursor &cursor, const a_decode_context &context,
                   a_record &record, an_error &error);
/*
Decode one record (opcode, its fixed operands and, when the frame allows
it, a trailing supp blob).  The supp payload structure (key value pairs of
scalars) is checked.  Operand values are not range-checked here.
*/

bool check_record_operands(const a_record &record, uint16_t stream_minor,
                           an_error &error);
/*
Check operand kinds, flag masks and enumerator ranges against the schema.
Unknown flag bits or enumerator values report a version error when the
stream's minor is greater than this reader's, else a format error.
*/

bool supp_pairs(const a_record &record, std::vector<std::pair<uint64_t,
                an_operand>> &pairs);
/* Decode the supp payload into pairs (for tools).  False if malformed. */

/* Brackets and scope regions. */

enum a_bracket_kind : uint8_t {
  bk_block, bk_if, bk_while, bk_do, bk_for, bk_switch, bk_tern, bk_land,
  bk_lor, bk_agg_init, bk_const_agg,
  bk_cleanup,      /* CLEANUP_BEGIN .. CLEANUP_BODY: the cleanup code */
  bk_fullexpr, bk_static_init, bk_meminit,
  bk_array,        /* ARRAY_CTOR/DTOR_BEGIN .. END (phase 0: ctor, 1: dtor) */
  bk_try           /* TRY_BEGIN .. TRY_END (phase 0: body, 1: a handler, 2: the
                      catch-all handler) */
};  /* a_bracket_kind */

const char *bracket_name(uint8_t kind);
/* A readable name for a bracket kind. */

/*
Scope regions (spec 8.3): the regions a LOCAL or MATERIALIZE_TEMP can belong
to.  The table in ecil_brackets.cpp says which records open and close which
region; a region close ends the lifetime of its locals (and, in C++, is where
their destruction happens).
*/
enum a_region_kind : uint8_t {
  rk_none = 0,
  rk_function,
  rk_block,        /* BLOCK_BEGIN .. BLOCK_END */
  rk_for_init,     /* FOR_BEGIN .. FOR_END */
  rk_if_arm,       /* IF_BEGIN .. IF_ELSE, IF_ELSE .. IF_END */
  rk_loop_body,    /* WHILE_BODY .. WHILE_END, DO_BEGIN .. DO_COND,
                      FOR_BODY .. FOR_END */
  rk_switch_body,  /* SWITCH_BEGIN .. SWITCH_END */
  rk_fullexpr,     /* FULLEXPR_BEGIN .. FULLEXPR_END */
  rk_static_init,  /* STATIC_INIT_BEGIN .. STATIC_INIT_END */
  rk_meminit,      /* MEMINIT_BEGIN .. MEMINIT_END */
  rk_array_body,   /* ARRAY_CTOR/DTOR_BEGIN .. END */
  rk_try_body,     /* TRY_BEGIN .. first CATCH_BEGIN (1.2) */
  rk_catch         /* CATCH_BEGIN .. next CATCH_BEGIN or TRY_END (1.2) */
};  /* a_region_kind */

/* Which record opens and closes which scope region (1.3: derived from
   ECIL_SCOPE_REGIONS in ecil_format.h, the table the writer's mirror uses
   too).  A region is what a LOCAL, a MATERIALIZE_TEMP or an active cleanup
   belongs to (spec 8.3). */
struct a_region_rule {
  uint8_t  opcode;
  uint8_t  closes;     /* Regions closed (innermost first). */
  uint8_t  opens;      /* Regions opened (after the closes). */
  uint8_t  open_kind;  /* a_region_kind of the opened region. */
};  /* a_region_rule */

extern const a_region_rule region_rules[];
extern const size_t region_rule_count;

/* What the bracket tracker must know about the function whose body is being
   read (ECIL 1.2: the constructor and destructor rules).  The reference
   checker fills it at FUNC_BEGIN and at the PARAM that is `this`. */
struct a_function_info {
  uint8_t   structor;    /* 0 an ordinary function, 1 a constructor, 2 a
                            destructor. */
  bool      complete;    /* The complete variant (C1/D1) of a pair. */
  bool      has_vbases;  /* The pair has virtual bases. */
  bool      dynamic;     /* The class of `this` has a vptr. */
  bool      nothrow_decl;  /* DECL_FUNC has NOTHROW. */
  uint32_t  cls;         /* G-id of the class of `this` (0 unknown). */

  a_function_info()
    : structor(0), complete(false), has_vbases(false), dynamic(false),
      nothrow_decl(false), cls(0)
    {}
  bool synthesized_d1() const
    { return structor == 2 && complete && has_vbases; }
};  /* a_function_info */

enum a_bracket_action : uint8_t {
  eba_none = 0,
  eba_open,      /* The record opens a bracket. */
  eba_advance,   /* The record moves the innermost bracket to its next
                    phase. */
  eba_close      /* The record closes the innermost bracket. */
};  /* a_bracket_action */

/* What a record did to the bracket and scope-region stacks, handed to the
   record handler with the record (all zero for a record that did nothing). */
struct a_scope_event {
  uint8_t   bracket_action;   /* a_bracket_action. */
  uint8_t   bracket_kind;     /* a_bracket_kind of the affected bracket. */
  uint8_t   opened;           /* Scope regions the record opened (0..1). */
  uint8_t   closed;           /* Scope regions it closed (0..2), innermost
                                 first in closed_kind. */
  uint8_t   closed_kind[2];   /* a_region_kind. */
  uint32_t  bracket_depth;    /* Open brackets after the record (function
                                 bodies are not brackets). */

  a_scope_event()
    : bracket_action(eba_none), bracket_kind(0), opened(0), closed(0),
      bracket_depth(0)
    { closed_kind[0] = closed_kind[1] = rk_none; }
};  /* a_scope_event */

/*
The one bracket matcher of the library: BEGIN/ELSE/END nesting, FUNC bodies
and the scope regions, on heap stacks.  The validator and (through
a_scope_event) the emitter share its result.  The effects on the id tables
(locals of a closed region die, a function's L-ids are dropped) are applied
by commit(), after the record handler ran, so a handler still sees the
closing scope's payloads.
*/
class a_bracket_tracker {
public:
  a_bracket_tracker();

  void begin_frame();
  bool check(const a_record &record, std::string &problem,
             a_scope_event &event);
  /* Apply the record's bracket rules.  False with a message in problem. */
  void note_local(size_t lid_index);
  /* A value L-id (at this index of the L-id table) belongs to the innermost
     open scope region. */
  void commit(a_id_tables &ids);
  /* After the handler: mark the locals of the regions the record closed as
     dead and drop a finished function's L-ids. */

  size_t function_depth() const
    { return function_bases_.size(); }
  size_t static_init_depth() const
    { return static_init_depth_; }
  bool static_init_is_global() const
  /* The innermost bracket is a STATIC_INIT opened outside a function: it
     has an L-id space of its own. */
    {
      return !brackets_.empty() && brackets_.back().kind == bk_static_init &&
             (brackets_.back().flags & abf_own_ids) != 0;
    }
  void mark_static_init_exit_only()
  /* The STATIC_INIT just opened may only hold the exit cleanup of a
     variable that has a VAR_INIT. */
    {
      if (!brackets_.empty() && brackets_.back().kind == bk_static_init)
        brackets_.back().flags |= abf_exit_only;
    }
  void set_function_info(const a_function_info &info)
  /* The reference checker's facts about the function being read. */
    { fn_ = info; }
  void set_lang_flags(uint32_t flags)
    { lang_flags_ = flags; }
  void mark_static_init_partial()
  /* The STATIC_INIT just opened is PARTIAL (1.1): it stores the dynamic
     elements of a variable that has a VAR_INIT. */
    {
      if (!brackets_.empty() && brackets_.back().kind == bk_static_init)
        brackets_.back().flags |= abf_partial;
    }
  size_t bracket_depth() const
    { return brackets_.size(); }
  void set_max_depth(uint32_t depth)
  /* Reject more than depth open brackets (0: no limit). */
    { max_depth_ = depth; }
  size_t max_depth_seen() const
  /* The most brackets plus open THROW_BEGINs after any record so far: the
     quantity the limit tests (it includes the record that exceeded it). */
    { return max_depth_seen_; }
  const char *innermost_name() const
    { return brackets_.empty() ? "" : bracket_name(brackets_.back().kind); }

private:
  struct a_bracket {
    uint8_t kind;
    uint8_t phase;
    uint8_t has_else;  /* bk_try: the number of handlers (saturating). */
    uint8_t case_ok;   /* A case label may sit here (a SWITCH body or BLOCKs
                          nested directly in it). */
    uint8_t flags = 0; /* bk_static_init: abf_*. */
    /* Cached by push_bracket, all index+1 into brackets_ within the current
       function (0: none). */
    uint32_t fullexpr_top = 0;  /* Innermost FULLEXPR at or below. */
    uint32_t arm_top = 0;       /* Innermost TERN/LAND/LOR at or below. */
    uint32_t outer_cond = 0;    /* Outermost TERN/LAND/LOR at or below. */
    uint32_t opaque_top = 0;    /* Innermost bracket that is not a TERN,
                                   LAND, LOR, AGG_INIT, C_AGG or CLEANUP. */
  };  /* a_bracket */
  enum { abf_exit_only = 1,   /* Only the exit cleanup of a variable that has
                                 a VAR_INIT. */
         abf_own_ids = 2,     /* Opened outside a function: fresh L-id
                                 space. */
         abf_partial = 4,     /* PARTIAL (1.1). */
         abf_content = 8,     /* A PARTIAL group has seen code that is not
                                 its exit cleanup. */
         abf_function_try = 16 };  /* bk_try: a function-try-block. */
  struct a_region {
    uint8_t kind;
    size_t  first;     /* Index into scope_locals_ of its first local. */
    uint32_t id;       /* Unique among the regions of the stream. */
  };  /* a_region */
  /* A cleanup whose range is open (begun with CLEANUP_BEGIN, past its
     CLEANUP_BODY). */
  struct a_cleanup {
    uint32_t region;        /* The a_region::id it ends with. */
    bool     deactivatable;
    bool     active;
    uint32_t fullexpr;      /* Index+1 of the innermost FULLEXPR bracket. */
    uint32_t arm;           /* Identity of the innermost conditional arm. */
  };  /* a_cleanup */
  struct a_throw {
    size_t   brackets;      /* Bracket depth at THROW_BEGIN. */
    size_t   cleanups;      /* Open cleanups at THROW_BEGIN. */
  };  /* a_throw */
  void push_bracket(a_bracket b);
  /* Open a bracket and cache the answers of the structural walks. */
  bool at_prologue_level() const;
  /* At the level where MEMINIT and VPTR_INIT may stand: the function body,
     or the body of its function-try-block. */
  bool end_prologue(std::string &problem);
  /* The constructor/destructor prologue ends: VPTR_INIT must have come. */
  uint32_t arm_identity() const;
  uint32_t fullexpr_identity() const;
  /* Index+1 of the innermost FULLEXPR bracket of the current function (0:
     none). */
  bool apply_regions(uint8_t opcode, std::string &problem,
                     a_scope_event &event);
  bool check_v1(const a_record &record, std::string &problem);
  /* The structural rules of the C++ records. */
  bool conditional_without_fullexpr() const;
  bool in_loop_condition() const;

  std::vector<a_bracket>   brackets_;
  std::vector<size_t>      function_bases_;  /* Bracket depth at each
                                                FUNC_BEGIN. */
  std::vector<a_region>    regions_;
  std::vector<size_t>      scope_locals_;
  uint32_t                 switch_depth_;
  uint32_t                 cleanup_code_depth_;  /* Open cleanup code parts. */
  uint32_t                 static_init_depth_;
  uint32_t                 fullexpr_depth_;
  uint32_t                 conditional_depth_;   /* Open TERN/LAND/LOR. */
  bool                     body_started_;        /* Past the ctor prologue. */
  uint32_t                 meminit_count_;
  bool                     meminit_delegation_;
  uint64_t                 meminit_last_idx_;
  size_t                   kill_from_;       /* Lowest region start closed by
                                                the last record. */
  bool                     ended_function_;
  /* ECIL 1.2 state. */
  a_function_info          fn_;
  uint32_t                 lang_flags_;
  bool                     eh_spec_seen_;
  bool                     function_try_seen_;
  bool                     vptr_seen_;
  bool                     prologue_checked_;
  uint8_t                  meminit_rank_;     /* The lowest MEMINIT kind rank
                                                 still allowed (vbase 0,
                                                 base 1, field 2). */
  uint8_t                  meminit_group_rank_;  /* Rank of the last group
                                                    (255: none). */
  uint8_t                  catch_head_;       /* 0 none; 1 after CATCH_BEGIN;
                                                 2 after its LOCAL. */
  uint64_t                 catch_local_;
  uint32_t                 next_region_id_;
  std::vector<a_cleanup>   cleanups_;
  std::vector<size_t>      active_deact_;  /* Indices into cleanups_ of the
                                              active DEACTIVATABLE ones. */
  uint32_t                 max_depth_ = 0;  /* 0: no limit. */
  size_t                   max_depth_seen_ = 0;  /* High-water mark. */
  std::vector<a_throw>     throws_;
};  /* a_bracket_tracker */

/* Reference checking. */

/* The longest unsupported_reason supp value (ECIL 1.1), in bytes. */
const uint64_t unsupported_reason_max = 255;

/*
Checks that every id a record refers to was introduced earlier: string ids
(STR), G-ids (TY_*, DECL_*), and L-ids within the current function (PARAM,
LOCAL, MATERIALIZE_TEMP, LABEL; a GOTO may precede its LABEL).  Also that
FIELD/EXTRACT/AGG_SEL/C_SEL name complete records with an index in range, the
declaration rules (kinds, effective names and one G-id per external symbol,
one body per function, CALL names a function) and the scope rule of the
locals.  The facts live in the shared id tables.  It runs inside
a_stream_reader after the section and bracket checks.
*/
class a_ref_checker {
public:
  a_ref_checker(a_id_tables &ids, a_bracket_tracker &tracker);

  bool replaying = false;
  uint64_t position = 0;
  /* The stream offset of the record being checked (the reader sets it). */
  uint64_t slot_base = ECIL_EXPAND_BASE;
  uint64_t slot_per_byte = ECIL_EXPAND_PER_BYTE;
  /* The vtable component budget (the reader's expansion options): the slots
     of all classes, and of the direct bases each class repeats in its
     vtable group, total at most slot_base + slot_per_byte * position. */
  /* A function body saved from an earlier frame is being replayed: the rules
     that a function or a static initializer is seen once do not apply. */

  void begin_frame();
  bool check(const a_record &record, std::string &problem);
  /* False with a message in problem when the record breaks a rule. */
  bool end_frame(std::string &problem);
  /* The frame is complete: no record body may still await its fields. */
  const a_function_info &function_info() const
  /* What the bracket tracker needs to know about the current function. */
    { return fn_info_; }

private:
  bool static_init_may_repeat(uint32_t var) const;
  /* A second STATIC_INIT_BEGIN of a variable is valid in the other body of a
     structor pair with virtual bases (K5a). */
  bool need_sid(const an_operand &op, bool optional, const char *what,
                std::string &problem);
  bool need_type(const an_operand &op, bool optional, std::string &problem);
  bool check_int_value(const an_operand &type, const an_operand &value,
                       const char *what, std::string &problem);
  /* An integer constant fits the width of its integer type. */
  bool need_complete(const an_operand &op, std::string &problem,
                     const a_gid_entry *&out);
  bool need_object(const an_operand &op, const char *what,
                   std::string &problem);
  bool chain_depth(a_gid_entry &e, std::string &problem) const;
  /* Set e.chain from its element; false past type_chain_max. */
  bool check_float_operand(const a_record &r, std::string &problem);
  bool charge_slots(uint64_t slots, std::string &problem);
  /* Add slots to the vtable component total; false past the budget. */
  uint64_t slots_total_ = 0;
  bool check_bitfield(const a_record &r, const a_gid_entry &e,
                      std::string &problem) const;
  /* A bit-field REC_FIELD's width and bit offset against its declared type
     e. */
  bool check_alignment(const an_operand &op, bool allow_zero,
                       std::string &problem);
  /* An alignment operand: a power of two up to layout_align_max (zero too,
     "the type's own", when allow_zero). */
  a_gid_entry *introduce(const an_operand &op, a_gid_kind kind,
                         std::string &problem);
  bool declare(const a_record &r, a_gid_kind kind, std::string &problem);
  bool apply_name(uint64_t g, a_gid_entry &entry, uint64_t sid,
                  uint64_t linkage, std::string &problem);
  bool introduce_local(const an_operand &op, a_lid_state state,
                       std::string &problem, uint32_t type = 0);
  bool check_selector(uint64_t index, uint64_t repeat, bool is_const,
                      std::string &problem);

  /* The function whose body is being read (a stack; nested bodies are
     rejected). */
  struct a_fn_state {
    uint32_t  ret_type;   /* Return type G-id. */
    uint32_t  params;     /* PARAM records so far. */
  };  /* a_fn_state */
  bool returns_aggregate() const;
  bool check_v1(const a_record &record, std::string &problem);
  /* The operand rules of the C++ records that need the id tables. */
  bool check_structor(const a_record &record, std::string &problem);
  bool check_supp(const a_record &record, std::string &problem);
  /* The meaning rules of the supp keys this reader knows (1.1:
     unsupported_reason). */
  uint64_t type_size(const a_gid_entry *e) const;
  /* The size in bytes of a field type, derived for pointers and arrays. */
  uint64_t field_end(const a_record &r, const a_gid_entry *e,
                     uint64_t type_g) const;
  /* The end offset of a REC_FIELD (0 for an EMPTY_FOR_ABI field). */
  bool check_comdat(uint64_t decl_flags, uint64_t linkage, a_gid_kind kind,
                    std::string &problem) const;
  /* COMDAT, linkonce_odr and weak_odr describe definitions (spec 11.2). */

  /* ECIL 1.2 (ecil_classes.cpp). */
  bool check_m4(const a_record &record, std::string &problem);
  /* The records of section 12 that need the id tables. */
  bool check_end(std::string &problem);
  /* At END: every TY_VPTR class has CLASS_INFO, every non-class typeinfo
     has its TYPEINFO_DEF. */
  bool finish_record_facts(std::string &problem);
  /* The last REC_FIELD of the current record was read: derive the facts. */
  bool not_a_type(const a_gid_entry *e) const;
  bool need_class_facts(uint64_t g, bool need_mangle, const char *what,
                        std::string &problem);
  /* The facts of class g (CLASS_MANGLE, CLASS_INFO, CLASS_BASES,
     CLASS_VFUNCS, CLASS_OVERRIDES, as far as its structure needs them) were
     sent. */
  bool class_of_function(const a_gid_entry *fn, uint32_t &cls) const;
  /* The class a member function's `this` points to. */
  uint64_t nvsize_estimate(const a_class_facts &f) const;
  bool check_class_info(const a_record &record, std::string &problem);
  bool check_class_bases(const a_record &record, std::string &problem);
  bool check_class_vfuncs(const a_record &record, std::string &problem);
  bool check_class_overrides(const a_record &record, std::string &problem);
  bool check_abi_data(const a_record &record, std::string &problem);
  bool check_typeinfo_def(const a_record &record, std::string &problem);
  bool check_exception_record(const a_record &record, std::string &problem);
  std::vector<uint32_t> throw_types_;   /* The types of the open THROW_BEGINs. */
  bool check_member_pointer_record(const a_record &record,
                                   std::string &problem);
  bool check_call_flags(const a_record &record, std::string &problem);
  const a_gid_entry *typeinfo_entry(const an_operand &op, bool class_kind,
                                    bool optional, std::string &problem);
  /* An operand naming a DECL_ABI_DATA typeinfo (of a class if class_kind). */

  a_id_tables             &ids_;
  a_bracket_tracker       &tracker_;
  uint64_t                 fields_pending_;
  uint32_t                 cur_record_;     /* TY_RECORD_BODY being read. */
  bool                     members_seen_;   /* A non-base field was read. */
  uint64_t                 cur_size_;       /* Its size and data size. */
  uint64_t                 cur_data_size_;
  uint64_t                 cur_end_;        /* End of its fields so far. */
  bool                     cur_union_;
  uint32_t                 ptr_bytes_;      /* HDR_TARGET ptr_bits / 8. */
  a_function_info          fn_info_;
  uint32_t                 fn_class_;       /* Class of the current `this`. */
  uint32_t                 fn_gid_ = 0;     /* The function being defined. */
  /* A guarded static local initialized in a structor pair with virtual bases
     may have a STATIC_INIT in each of the two bodies (K5a, 12.3): per
     variable, the function of the first one and the number so far. */
  std::map<uint32_t, std::pair<uint32_t, uint8_t>>
                           static_inits_;
  std::map<uint32_t, uint32_t>
                           structor_partner_;  /* Each STRUCTOR function's
                                                  other variant. */
  bool                     allow_vptr_;     /* Reading a REC_FIELD type. */
  bool                     vbase_seen_;     /* Current record: a virtual
                                               base field was read. */
  uint32_t                 vptr_fields_;    /* Current record: TY_VPTR fields
                                               so far. */
  uint32_t                 layout_class_;   /* A class whose layout facts must
                                               follow its body directly. */
  uint8_t                  layout_expect_;  /* 0 none; 1 CLASS_MANGLE (or
                                               CLASS_INFO); 2 CLASS_INFO; 3
                                               CLASS_BASES. */
  std::vector<a_fn_state>  fns_;
  std::vector<bool>        static_own_ids_;  /* Per open STATIC_INIT. */
  std::vector<uint32_t>    agg_targets_;
  std::vector<uint32_t>    const_targets_;
};  /* a_ref_checker */

/* Stream reading. */

struct a_preamble {
  uint16_t major;
  uint16_t minor;
  uint32_t features;
};  /* a_preamble */

struct a_frame_info {
  uint8_t        kind;
  uint8_t        flags;
  uint16_t       reserved;
  uint32_t       length;     /* Payload length. */
  uint64_t       offset;     /* Stream offset of the frame header. */
  int64_t        index;      /* Zero-based frame number. */
  const uint8_t *payload;
};  /* a_frame_info */

struct a_record_context {
  const a_frame_info *frame;
  bool                in_body;   /* After the first FUNC_BEGIN of a region. */
  uint32_t            function_depth;
  uint64_t            offset;    /* Stream offset of the record. */
  a_scope_event       scope;     /* Bracket and scope-region effects. */

  a_record_context()
    : frame(nullptr), in_body(false), function_depth(0), offset(0)
    {}
};  /* a_record_context */

/*
Client of the reader.  Each callback returns false to stop (the client
then holds its own error); the reader returns false from consume and
leaves error() empty.
*/
class a_stream_handler {
public:
  virtual ~a_stream_handler() {}
  virtual bool on_preamble(const a_preamble &preamble) = 0;
  virtual bool on_frame_begin(const a_frame_info &frame) = 0;
  virtual bool on_record(const a_record &record,
                         const a_record_context &context) = 0;
  virtual bool on_frame_end(const a_frame_info &frame) = 0;
  virtual bool on_extension_frame(const a_frame_info &frame) = 0;
};  /* a_stream_handler */

struct a_reader_options {
  bool check;          /* Validate sections, brackets, operands, features. */
  size_t max_frame;    /* Reject payloads larger than this. */
  uint64_t max_const_elements;       /* Constant expansion budget: the base
                                        (ECIL_EXPAND_BASE) ... */
  uint64_t const_elements_per_byte;  /* ... and the elements allowed per
                                        stream byte read.  The emitter
                                        charges what it materializes
                                        against base + per_byte * bytes. */
  uint32_t max_depth;  /* Reject a counted depth above this (open brackets,
                          THROWs and active cleanups); 0: no limit
                          (the default is ECIL_MAX_DEPTH_DEFAULT: every
                          consumer is capped unless its caller says
                          otherwise). */

  a_reader_options()
    : check(true), max_frame(size_t(1) << 30),
      max_const_elements(ECIL_EXPAND_BASE),
      const_elements_per_byte(ECIL_EXPAND_PER_BYTE),
      max_depth(ECIL_MAX_DEPTH_DEFAULT)
    {}
};  /* a_reader_options */

inline uint32_t depth_limit_from_setting(uint32_t setting)
/*
The one mapping of the depth limit settings (M6.1d): the C API option
max_depth (0: the library default, UINT32_MAX: no limit, otherwise the
limit) to the reader's limit (0: no limit).  Command-line options are
mapped to an API setting by their tool (N >= 1: N; 0: no limit, so
UINT32_MAX; not given: 0).
*/
{
  return setting == 0 ? ECIL_MAX_DEPTH_DEFAULT
         : setting == UINT32_MAX ? 0 : setting;
}  /* depth_limit_from_setting */

class a_stream_reader {
public:
  a_stream_reader(a_stream_handler &handler,
                  const a_reader_options &options = a_reader_options());

  bool consume(const void *bytes, size_t length);
  /*
  Feed the next bytes.  Whole frames inside the chunk are decoded in
  place; a partial trailing frame is buffered.  Return false on a stream
  error (see error()) or when a handler callback stopped.
  */

  bool finish();
  /* Check that F_END or F_ABORT was seen.  Return false otherwise. */

  bool replay_body(const uint8_t *begin, const uint8_t *end,
                   uint64_t base_offset, const a_frame_info &frame,
                   a_stream_handler &sink);
  /* Run the bracket tracker, the id checks (without the once-only
     definition rules) and the handler over the records of one function body
     saved from an earlier frame (lazy emission).  base_offset is the stream
     offset of begin; frame is the frame the records came from. */
  const a_function_info &last_function_info() const
  /* What the checker learned about the function it read last. */
    { return refs_.function_info(); }
  const a_reader_options &options() const
    { return options_; }
  size_t max_bracket_depth() const
  /* The validator's high-water mark of open brackets (--stats). */
    { return tracker_.max_depth_seen(); }
  const an_error &error() const
    { return error_; }
  bool stopped_by_handler() const
    { return stopped_; }
  bool complete() const
    { return state_ == state_done; }
  bool aborted() const
    { return aborted_; }
  uint64_t offset() const
    { return offset_; }
  int64_t frames_seen() const
    { return frame_count_; }
  const a_preamble &preamble() const
    { return preamble_; }
  a_id_tables &ids()
  /* The id tables the validator fills (strings, G-ids, L-ids).  They are
     populated only while the reader validates (options.check). */
    { return ids_; }
  uint32_t end_frame_count() const
    { return end_n_frames_; }
  uint32_t end_status() const
    { return end_status_; }

private:
  enum a_state {
    state_preamble,
    state_frame_header,
    state_done
  };  /* a_state */

  size_t unit_size(const uint8_t *view, size_t view_size, bool &ok);
  bool process_unit(const uint8_t *data);
  bool process_preamble(const uint8_t *data);
  bool process_frame(const uint8_t *header, const uint8_t *payload);
  bool process_records(const a_frame_info &frame);
  bool check_section(const a_record &record, const a_frame_info &frame,
                     bool &in_body);
  bool check_brackets(const a_record &record, a_scope_event &event);
  bool check_refs(const a_record &record);
  bool fail(an_error_kind kind, const std::string &message, uint64_t offset);

  a_stream_handler  &handler_;
  a_reader_options   options_;
  a_state            state_;
  a_preamble         preamble_;
  an_error           error_;
  bool               stopped_;
  bool               aborted_;
  bool               seen_end_;
  uint64_t           offset_;      /* Bytes consumed so far. */
  int64_t            frame_count_;
  uint32_t           end_n_frames_;
  uint32_t           end_status_;
  std::vector<uint8_t>
                     pending_;     /* Partial preamble, header or frame. */
  a_id_tables        ids_;
  a_bracket_tracker  tracker_;
  a_ref_checker      refs_;
};  /* a_stream_reader */

}  /* namespace ecil */

#endif /* ECIL_READER_H */
