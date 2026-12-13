; Abstract one-slot checked registry with immutable positive schema.
; No executable authentication, C refinement, or weak-memory claim.
(set-logic QF_LIA)
(declare-const baseline Int)
(declare-const slot Int) ; 0 empty, 1 admitted
(declare-const schema Int)
(declare-const compatible Bool)
(declare-const pins Int)
(declare-const op Int) ; 0 raw, 1 checked, 2 pin, 3 release, 4 collect
(declare-const input Int)
(declare-const match_contract Bool)
(define-fun inv ((s Int)(c Int)(ok Bool)(p Int)) Bool
 (and (>= p 0) (or (and (= s 0) (= c 0) (not ok) (= p 0))
                   (and (= s 1) (= c baseline) ok))))
(assert (> baseline 0))
(define-fun admit () Bool (and (= op 1) (= slot 0) match_contract (= input baseline)))
(define-fun pin () Bool (and (= op 2) (= slot 1) (= input baseline)))
(define-fun release () Bool (and (= op 3) (> pins 0)))
(define-fun collect () Bool (and (= op 4) (= slot 1) (= pins 0)))
(define-fun ns () Int (ite admit 1 (ite collect 0 slot)))
(define-fun nc () Int (ite admit input (ite collect 0 schema)))
(define-fun nok () Bool (ite admit match_contract (ite collect false compatible)))
(define-fun np () Int (ite pin (+ pins 1) (ite release (- pins 1) pins)))
(push)(assert (not (inv 0 0 false 0)))(check-sat)(pop)
(assert (inv slot schema compatible pins))
(push)(assert (not (inv ns nc nok np)))(check-sat)(pop)
(push)(assert (= op 0))(assert (or (distinct ns slot)(distinct nc schema)(distinct nok compatible)(distinct np pins)))(check-sat)(pop)
(push)(assert pin)(assert (distinct input schema))(check-sat)(pop)
(push)(assert collect)(assert (> pins 0))(check-sat)(pop)
(push)(assert admit)(check-sat)(pop)
; Omitted checks permit bad transitions.
(push)(assert (= slot 0))(assert (= op 0))(assert (not (inv 1 input false 0)))(check-sat)(pop)
(push)(assert (= slot 0))(assert (= op 1))(assert (= input baseline))(assert (not match_contract))(assert (not (inv 1 input match_contract 0)))(check-sat)(pop)
(push)(assert (= slot 1))(assert (= op 2))(assert (distinct input schema))(check-sat)(pop)
