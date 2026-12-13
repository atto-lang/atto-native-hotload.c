; Serialized cell dispatch contract: unbounded mathematical generation/schema IDs.
; Abstract induction, not C refinement, scheduler, executable authentication or memory ordering.
(set-logic QF_LIA)
(declare-const g Int)(declare-const s Int)
(declare-const cg Int)(declare-const cs Int)
(declare-const eg Int)(declare-const es Int)
(declare-const a Int)(declare-const req Int)
(declare-const target Int)(declare-const schema Int)
(declare-const route Int)(declare-const image Bool)
(define-fun inv ((g Int)(s Int)(cg Int)(cs Int)(eg Int)(es Int)) Bool
 (and (>= g 0)(>= s 0)(>= cg 0)(>= cs 0)(>= eg 0)(>= es 0)
      (= (= g 0) (= s 0)) (= (= cg 0) (= cs 0)) (= (= eg 0) (= es 0))
      (=> (= g 0) (and (= cg 0) (= eg 0)))
      (=> (> eg 0) (and (= eg g) (= es s) (= cg 0)))))
(define-fun idle () Bool (and (> g 0) (= cg 0) (= eg 0)))
(define-fun begin () Bool (and (= a 0) idle (= req s) image))
(define-fun finish () Bool (and (= a 1) (> eg 0)))
(define-fun prepare () Bool (and (= a 2) idle (> target 0) (> schema 0)))
(define-fun commit () Bool (and (= a 3) (> cg 0)))
(define-fun abort () Bool (and (= a 4) (> cg 0)))
(define-fun destroy () Bool (and (= a 5) idle))
(define-fun ng () Int (ite destroy 0 (ite commit cg g)))
(define-fun ns () Int (ite destroy 0 (ite commit cs s)))
(define-fun ncg () Int (ite prepare target (ite (or commit abort) 0 cg)))
(define-fun ncs () Int (ite prepare schema (ite (or commit abort) 0 cs)))
(define-fun neg () Int (ite begin g (ite finish 0 eg)))
(define-fun nes () Int (ite begin s (ite finish 0 es)))
; 1 initial invariant, then 2 inductive preservation over every action.
(push)(assert (not (inv 1 1 0 0 0 0)))(check-sat)(pop)
(assert (inv g s cg cs eg es))
(push)(assert (not (inv ng ns ncg ncs neg nes)))(check-sat)(pop)
; 3 no live code/state identity change while a turn is active.
(push)(assert (> eg 0))(assert (or (distinct ng g)(distinct ns s)(> ncg 0)))(check-sat)(pop)
; 4 no dispatch during candidate preparation or with wrong schema/missing image.
(push)(assert (or (> cg 0)(distinct req s)(not image)))(assert begin)(check-sat)(pop)
; 5 dispatch selects cell generation regardless of global route.
(push)(assert begin)(assert (or (distinct neg g)(distinct nes s)))(check-sat)(pop)
; 6 abort cannot replace live generation or schema.
(push)(assert abort)(assert (or (distinct ng g)(distinct ns s)))(check-sat)(pop)
; 7 destroy cannot be admitted while an image is borrowed.
(push)(assert (> eg 0))(assert destroy)(check-sat)(pop)
; 8-11 witnesses for unsafe alternatives: global routing, migration during a turn,
; ignoring schema, and destroying a borrowed cell.
(push)(assert begin)(assert (> route 0))(assert (distinct route g))(assert (not (inv ng ns ncg ncs route nes)))(check-sat)(pop)
(push)(assert (> eg 0))(assert (> target 0))(assert (> schema 0))(assert (not (inv g s target schema eg es)))(check-sat)(pop)
(push)(assert idle)(assert image)(assert (> req 0))(assert (distinct req s))(assert (not (inv g s cg cs g req)))(check-sat)(pop)
(push)(assert (> eg 0))(assert (not (inv 0 0 cg cs eg es)))(check-sat)(pop)
