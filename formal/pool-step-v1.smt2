; MODEL_ONLY: one slot, serialized transitions, callback returns an outcome.
; Tokens are abstract monotone integers; no overflow, C memory model or
; scheduler fairness proof. A cleaned outcome is trusted host evidence.
(set-logic QF_LIA)
(declare-const p Int) ; idle=0, running=1, suspended=2
(declare-const e Bool)
(declare-const c Bool)
(declare-const t Int) ; current token, never reused in this slot
(declare-const g Int) ; current image: routed=1, retired=2, collected=0
(declare-const presented Int)
(declare-const op Int)
(define-fun live ((x Int)) Bool (distinct x 0))
(define-fun inv ((x Int) (y Bool) (z Bool) (k Int) (i Int)) Bool
  (and (<= 0 x) (<= x 2) (>= k 0) (<= 0 i) (<= i 2)
       (=> y (= x 1)) (=> z (live x))
       (=> (live x) (and (> k 0) (distinct i 0)))))
(define-fun valid () Bool (and (live p) (= presented t)))
; begin, enter, request, settle-retain, settle-suspend, settle-finish,
; settle-cleaned, settle-invalid, resume, external-finish, external-cleaned,
; retire, collect, external-suspend (0..13)
(define-fun begin () Bool (and (= op 0) (= p 0) (= g 1)))
(define-fun enter () Bool (and (= op 1) (= p 1) valid (not e)))
(define-fun request () Bool (and (= op 2) valid))
(define-fun settle () Bool (and (<= 3 op) (<= op 7) e))
(define-fun yield-step () Bool (and settle (= op 4)))
(define-fun terminal-step () Bool (and settle (or (= op 5) (= op 6))))
(define-fun resume () Bool (and (= op 8) (= p 2) valid (not e)))
(define-fun terminal-external () Bool
  (and valid (not e) (or (and (= op 9) (= p 1)) (= op 10))))
(define-fun retire () Bool (and (= op 11) (= g 1)))
(define-fun collect () Bool (and (= op 12) (= g 2) (not (live p))))
(define-fun suspend-external () Bool (and (= op 13) (= p 1) valid (not e)))
(define-fun terminal () Bool (or terminal-step terminal-external))
(define-fun yield-any () Bool (or yield-step suspend-external))
(define-fun p1 () Int (ite terminal 0 (ite yield-any 2 (ite (or begin resume) 1 p))))
(define-fun e1 () Bool (or enter (and e (not settle))))
(define-fun c1 () Bool (and (not (or terminal begin)) (or c request)))
(define-fun t1 () Int (ite (or begin yield-any resume) (+ t 1) t))
(define-fun g1 () Int (ite collect 0 (ite retire 2 g)))
(assert (inv p e c t g))
(assert (and (<= 0 op) (<= op 13)))
; 1 initial invariant
(push) (assert (not (inv 0 false false 0 1))) (check-sat) (pop)
; 2 induction
(push) (assert (not (inv p1 e1 c1 t1 g1))) (check-sat) (pop)
; 3 request never changes pin, execution, token or image
(push) (assert request) (assert (or (not c1) (distinct p1 p) (distinct e1 e) (distinct t1 t) (distinct g1 g))) (check-sat) (pop)
; 4 wrong token cannot request, enter or externally change a frame
(push) (assert (not valid)) (assert (or enter request resume terminal-external suspend-external)) (check-sat) (pop)
; 5 active execution excludes external settlement or second entry
(push) (assert e) (assert (or enter terminal-external suspend-external resume collect)) (check-sat) (pop)
; 6 atomic yield preserves image and cancellation, fences old token
(push) (assert yield-step) (assert (or e1 (distinct p1 2) (distinct c1 c) (distinct g1 g) (<= t1 t))) (check-sat) (pop)
; 7 resume preserves cancellation and pinned image
(push) (assert resume) (assert (or (distinct c1 c) (distinct g1 g) (<= t1 t))) (check-sat) (pop)
; 8 retain/invalid outcomes do not drop frame, token or cancellation
(push) (assert settle) (assert (or (= op 3) (= op 7))) (assert (or e1 (distinct p1 p) (distinct t1 t) (distinct c1 c) (distinct g1 g))) (check-sat) (pop)
; 9 terminal step atomically clears execution and request
(push) (assert terminal-step) (assert (or e1 c1 (live p1))) (check-sat) (pop)
; 10 a new incarnation cannot inherit old cancellation
(push) (assert begin) (assert (or c1 (<= t1 t))) (check-sat) (pop)
; counterexample: request releases a running lease
(push) (assert e) (assert request) (assert (not (inv 0 e true t g))) (check-sat) (pop)
; counterexample: stale token requests cancellation if guard removed
(push) (assert (live p)) (assert (distinct presented t)) (assert (not c)) (assert (= op 2)) (check-sat) (pop)
; counterexample: split settlement leaves running phase without guard;
; external terminal cleanup can then run before the intended suspension.
(push) (assert yield-step) (assert (inv p false c t g)) (assert (= p 1)) (assert valid) (check-sat) (pop)
