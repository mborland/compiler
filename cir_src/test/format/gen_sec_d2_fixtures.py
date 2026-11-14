#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Writes the fixtures that need a generated body (M6.1c, SEC-D2-1 to -3):

  python3 gen_sec_d2_fixtures.py   (from this directory; rewrites fixtures/)

The vtable-group fixtures use cirgen/gen_s1_stress.py's `ladder` kind: the
last class of K + 1 levels has 2^K subobjects.  The group budget (spec 13.1,
"Vtable group budget") accepts K = 18 and rejects K = 19; the `plain` kind
(a ladder of classes without a vptr under one dynamic class) is accepted at
K = 21 and rejected at K = 22.  Only the rejected streams are fixtures (a good
fixture must be in the canonical text of ecil-dump); the accepted sizes are in
the lit test cirgen/bad-cxx-vtable-group-budget.test.
"""
import importlib.util
import os

HERE = os.path.dirname(os.path.abspath(__file__))
CIRGEN = os.path.join(HERE, "..", "cirgen")


def load_generator():
    spec = importlib.util.spec_from_file_location(
        "gen_s1_stress", os.path.join(CIRGEN, "gen_s1_stress.py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def header():
    with open(os.path.join(CIRGEN, "Inputs", "header12_cxx_rtti.txt")) as f:
        return f.read()


def write(name, expect, body):
    path = os.path.join(HERE, "fixtures", name)
    with open(path, "w") as f:
        if expect:
            f.write("; expect: %s\n" % expect)
        f.write(body)


def main():
    gen = load_generator()
    write("bad_sec_d2_vtable_ladder_k19.txt",
          "format CLASS_BASES: the virtual function slots of the classes "
          "total", header() + gen.ladder(19))
    write("bad_sec_d2_vtable_plain_k22.txt",
          "format CLASS_BASES: the virtual function slots of the classes "
          "total", header() + gen.plain(22))


main()
