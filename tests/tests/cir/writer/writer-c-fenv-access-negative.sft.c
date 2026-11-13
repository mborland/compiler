//type:fn
//options:--c99 --diag_error=cir_warning
//require:BACK_END_TYPE 3
/* #pragma STDC FENV_ACCESS ON (P-1): the CIR back end does not keep the
   rounding mode and the exception flags across floating-point operations (a
   division may be folded or moved over fesetround and fetestexcept), so the
   pragma is diagnosed where it turns the access on, at file scope or in a
   block, and ignored by default (a warning, as gcc ignores it).  OFF and
   DEFAULT are not diagnosed.  Run through --diag_error=cir_warning this is
   the negative test of the row c99.fenv_access. */
double file_scope(double a, double b);
#pragma STDC FENV_ACCESS ON
double file_scope(double a, double b) { return a / b; }
#pragma STDC FENV_ACCESS OFF
double after_off(double a, double b) { return a / b; }
double block_scope(double a, double b)
{
#pragma STDC FENV_ACCESS ON
  return a / b;
}
#pragma STDC FENV_ACCESS DEFAULT
