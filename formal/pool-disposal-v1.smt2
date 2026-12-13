; MODEL_ONLY: two generation slots, arbitrary nonnegative pin counts and
; abstract integer resource identities. Registry operations are serialized;
; disposal runs outside serialization and may overlap other slot operations.
; No C memory model, callback termination, pointer/OS close or fairness proof.
(set-logic ALL)
(declare-datatype Slot ((slot (phase Int) (pins Int) (key Int) (job Bool))))
(define-fun free () Int 0)
(define-fun ready () Int 1)
(define-fun active () Int 2)
(define-fun retiring () Int 3)
(define-fun disposing () Int 4)
(define-fun empty () Slot (slot free 0 0 false))
(define-fun valid ((s Slot)) Bool
  (and (<= free (phase s)) (<= (phase s) disposing)
       (>= (pins s) 0) (>= (key s) 0)
       (= (job s) (= (phase s) disposing))
       (=> (= (phase s) free) (= s empty))
       (=> (= (phase s) disposing) (= (pins s) 0))))
(define-fun inv ((s Slot) (t Slot)) Bool
  (and (valid s) (valid t)
       (not (and (= (phase s) active) (= (phase t) active)))
       (or (= (key s) 0) (= (key t) 0) (distinct (key s) (key t)))))
(define-fun begin ((s Slot) (n Slot)) Bool
  (and (= (phase s) retiring) (= (pins s) 0)
       (= n (slot disposing 0 (key s) true))))
(define-fun end-ok ((s Slot) (n Slot)) Bool
  (and (= (phase s) disposing) (= n empty)))
(define-fun end-fail ((s Slot) (n Slot)) Bool
  (and (= (phase s) disposing) (= n (slot retiring 0 (key s) false))))
(define-fun step ((s Slot) (n Slot) (other Slot)) Bool
  (or (= s n)
      ; stage (zero denotes unowned), reserve the identity across disposal
      (and (= (phase s) free) (= (phase n) ready) (= (pins n) 0)
           (not (job n)) (>= (key n) 0)
           (or (= (key n) 0) (distinct (key n) (key other))))
      (and (= (phase s) ready) (distinct (phase other) active)
           (= n (slot active (pins s) (key s) false)))
      (and (= (phase s) active) (= n (slot ready (pins s) (key s) false)))
      (and (= (phase s) active) (= n (slot active (+ (pins s) 1) (key s) false)))
      (and (> (pins s) 0) (= n (slot (phase s) (- (pins s) 1) (key s) false)))
      (and (= (phase s) ready) (= n (slot retiring (pins s) (key s) false)))
      (begin s n) (end-ok s n) (end-fail s n)))
(define-fun cutover ((s Slot) (t Slot) (n Slot) (m Slot)) Bool
  (and (= (phase s) active) (= (phase t) ready)
       (= n (slot ready (pins s) (key s) false))
       (= m (slot active (pins t) (key t) false))))
(define-fun next ((s Slot) (t Slot) (n Slot) (m Slot)) Bool
  (or (and (step s n t) (= t m)) (and (step t m s) (= s n))
      (cutover s t n m) (cutover t s m n)))
(declare-const a Slot)
(declare-const b Slot)
(declare-const c Slot)
(declare-const d Slot)
; 1 initial invariant
(push) (assert (not (inv empty empty))) (check-sat) (pop)
; 2 all atomic transitions preserve invariant
(push) (assert (inv a b)) (assert (next a b c d))
(assert (not (inv c d))) (check-sat) (pop)
; 3 pins exclude disposal entry
(push) (assert (> (pins a) 0)) (assert (begin a c)) (check-sat) (pop)
; 4 no second disposer can claim the slot
(push) (assert (= (phase a) disposing)) (assert (begin a c)) (check-sat) (pop)
; 5 before completion, no route/pins/identity change in the disposing slot
(push) (assert (inv a b)) (assert (= (phase a) disposing))
(assert (next a b c d)) (assert (not (end-ok a c))) (assert (not (end-fail a c)))
(assert (distinct a c)) (check-sat) (pop)
; 6 failed callback preserves reserved identity and permits retry
(push) (assert (inv a b)) (assert (end-fail a c))
(assert (not (and (= (key a) (key c)) (begin c a)))) (check-sat) (pop)
; 7 other slot cannot stage the reserved owned identity
(push) (assert (inv a b)) (assert (= (phase a) disposing)) (assert (> (key a) 0))
(assert (= b empty)) (assert (step b d a)) (assert (= (key d) (key a))) (check-sat) (pop)
; 8 success frees exactly its slot
(push) (assert (end-ok a c)) (assert (not (= c empty))) (check-sat) (pop)
; SAT control: live pins with weakened begin guard
(push) (assert (inv a b)) (assert (= (phase a) retiring)) (assert (> (pins a) 0))
(assert (= c (slot disposing 0 (key a) true))) (check-sat) (pop)
; SAT control: prematurely dropped identity allows duplicate ownership
(push) (assert (inv a b)) (assert (= (phase a) disposing)) (assert (> (key a) 0))
(assert (= b empty)) (assert (= c (slot disposing 0 0 true)))
(assert (step b d c)) (assert (= (key d) (key a))) (check-sat) (pop)
; SAT control: weakened begin allows two claims on one slot
(push) (assert (inv a b)) (assert (= (phase a) disposing))
(assert (= c (slot disposing 0 (key a) true))) (check-sat) (pop)
