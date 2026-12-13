; Abstract bit-vector compatibility contract, matching the v1 C predicate.
; No pointer safety, artifact trust, C refinement or loader claim.
(set-logic QF_BV)
(declare-const am (_ BitVec 64))(declare-const av (_ BitVec 64))
(declare-const ac (_ BitVec 64))(declare-const asc (_ BitVec 64))
(declare-const ap (_ BitVec 64))(declare-const af (_ BitVec 64))
(declare-const au (_ BitVec 64))
(declare-const bm (_ BitVec 64))(declare-const bv (_ BitVec 64))
(declare-const bc (_ BitVec 64))(declare-const bs (_ BitVec 64))
(declare-const bp (_ BitVec 64))(declare-const bf (_ BitVec 64))
(declare-const bu (_ BitVec 64))
(define-fun valid ((m (_ BitVec 64))(v (_ BitVec 64))(c (_ BitVec 64))(f (_ BitVec 64))(u (_ BitVec 64))) Bool
 (and (= m #x3154434f4f545441) (= v (_ bv1 64))
      (bvuge c (_ bv1 64)) (bvule c (_ bv4096 64))
      (= (bvand f (bvnot (_ bv1 64))) (_ bv0 64)) (distinct u (_ bv0 64))))
(define-fun va () Bool (valid am av ac af au))
(define-fun vb () Bool (valid bm bv bc bf bu))
(define-fun shape () Bool (and (= ac bc) (= asc bs) (= ap bp) (= au bu)))
(define-fun sync () Bool (and (= af (_ bv0 64)) (= bf (_ bv0 64))))
(define-fun accept () Bool (and va vb shape sync))
; 1 malformed descriptors never accepted.
(push)(assert accept)(assert (not (and va vb)))(check-sat)(pop)
; 2 no mismatched state, DATA, CONTROL or field count.
(push)(assert accept)(assert (not shape))(check-sat)(pop)
; 3 no task profile admitted.
(push)(assert accept)(assert (not sync))(check-sat)(pop)
; 4 valid synchronous identical descriptors always accepted.
(push)(assert va)(assert (= af (_ bv0 64)))(assert (= am bm))(assert (= av bv))(assert shape)(assert (= af bf))(assert (not accept))(check-sat)(pop)
; 5 compatibility symmetric.
(push)(assert (xor accept (and vb va (= bc ac) (= bs asc) (= bp ap) (= bu au) (= bf (_ bv0 64)) (= af (_ bv0 64)))))(check-sat)(pop)
; 6 nonvacuity: valid synchronous compatible pair exists.
(push)(assert accept)(check-sat)(pop)
; 7-10 omission mutants admit incompatible candidates.
(push)(assert (and va vb sync (= ac bc) (= ap bp) (= au bu) (distinct asc bs)))(check-sat)(pop)
(push)(assert (and va vb sync (= ac bc) (= asc bs) (= au bu) (distinct ap bp)))(check-sat)(pop)
(push)(assert (and va vb sync (= ac bc) (= asc bs) (= ap bp) (distinct au bu)))(check-sat)(pop)
(push)(assert (and va vb shape (distinct af (_ bv0 64))))(check-sat)(pop)
