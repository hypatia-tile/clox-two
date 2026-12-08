/-!
# Values (S0)

Pure values for the math model. Numbers are `Int` in Phase 1 so equality and
arithmetic stay decidable; the C VM uses IEEE doubles. Integer smoke fixtures
still match exactly.
-/

namespace Clox.Value

inductive Value where
  | nil
  | bool (b : Bool)
  | num (n : Int)
  deriving Repr, DecidableEq, Inhabited

open Value

/-- Render like Lox `print` for integer / bool / nil fixtures. -/
def Value.toPrintString : Value → String
  | .nil => "nil"
  | .bool true => "true"
  | .bool false => "false"
  | .num n => toString n

end Clox.Value
