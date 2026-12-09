/-!
# Values (S0–S2)

Pure values for the math model. Numbers are `Int` so equality and arithmetic
stay decidable; the C VM uses IEEE doubles. Strings are Lean `String` (C uses
heap objects). Integer / string smoke fixtures still match exactly.
-/

namespace Clox.Value

inductive Value where
  | nil
  | bool (b : Bool)
  | num (n : Int)
  | str (s : String)
  deriving Repr, DecidableEq, Inhabited

open Value

/-- Render like Lox `print` for fixtures. -/
def Value.toPrintString : Value → String
  | .nil => "nil"
  | .bool true => "true"
  | .bool false => "false"
  | .num n => toString n
  | .str s => s

end Clox.Value
