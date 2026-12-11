------------------------- MODULE GenerationLedger -------------------------
EXTENDS Naturals, FiniteSets

CONSTANTS MaxGen, MaxTicket, MaxEpoch
ASSUME /\ MaxGen \in Nat \ {0}
       /\ MaxTicket \in Nat \ {0}
       /\ MaxEpoch \in Nat \ {0}

Gen == 1..MaxGen
Tickets == 1..MaxTicket
VARIABLES last, ticket, active, epoch, gen, lease
vars == <<last, ticket, active, epoch, gen, lease>>

Init ==
    /\ last = 0
    /\ ticket = 0
    /\ active = 0
    /\ epoch = 0
    /\ gen = [g \in Gen |-> "empty"]
    /\ lease = [t \in Tickets |-> 0]

Stage ==
    /\ last < MaxGen
    /\ last' = last + 1
    /\ gen' = [gen EXCEPT ![last + 1] = "ready"]
    /\ UNCHANGED <<ticket, active, epoch, lease>>

Publish(g, expected) ==
    /\ expected = epoch
    /\ epoch < MaxEpoch
    /\ gen[g] = "ready"
    /\ g # active
    /\ active' = g
    /\ epoch' = epoch + 1
    /\ UNCHANGED <<last, ticket, gen, lease>>

Clear(expected) ==
    /\ expected = epoch
    /\ epoch < MaxEpoch
    /\ active # 0
    /\ active' = 0
    /\ epoch' = epoch + 1
    /\ UNCHANGED <<last, ticket, gen, lease>>

Acquire ==
    /\ active # 0
    /\ ticket < MaxTicket
    /\ ticket' = ticket + 1
    /\ lease' = [lease EXCEPT ![ticket + 1] = active]
    /\ UNCHANGED <<last, active, epoch, gen>>

Release(t) ==
    /\ lease[t] # 0
    /\ lease' = [lease EXCEPT ![t] = 0]
    /\ UNCHANGED <<last, ticket, active, epoch, gen>>

Retire(g) ==
    /\ gen[g] = "ready"
    /\ active # g
    /\ gen' = [gen EXCEPT ![g] = "retiring"]
    /\ UNCHANGED <<last, ticket, active, epoch, lease>>

Collect(g) ==
    /\ gen[g] = "retiring"
    /\ \A t \in Tickets : lease[t] # g
    /\ gen' = [gen EXCEPT ![g] = "empty"]
    /\ UNCHANGED <<last, ticket, active, epoch, lease>>

Next ==
    \/ Stage
    \/ \E g \in Gen, e \in 0..MaxEpoch : Publish(g,e)
    \/ \E e \in 0..MaxEpoch : Clear(e)
    \/ Acquire
    \/ \E t \in Tickets : Release(t)
    \/ \E g \in Gen : Retire(g) \/ Collect(g)

Spec == Init /\ [][Next]_vars

TypeOK ==
    /\ last \in 0..MaxGen
    /\ ticket \in 0..MaxTicket
    /\ active \in 0..MaxGen
    /\ epoch \in 0..MaxEpoch
    /\ gen \in [Gen -> {"empty", "ready", "retiring"}]
    /\ lease \in [Tickets -> 0..MaxGen]

ServingReady == active = 0 \/ (active \in Gen /\ gen[active] = "ready")
LeaseKeepsImage ==
    \A t \in Tickets :
        lease[t] = 0 \/ (lease[t] \in Gen /\ gen[lease[t]] # "empty")
NoFutureIds ==
    /\ \A g \in Gen : g > last => gen[g] = "empty"
    /\ \A t \in Tickets : t > ticket => lease[t] = 0
Safety == TypeOK /\ ServingReady /\ LeaseKeepsImage /\ NoFutureIds

=============================================================================
