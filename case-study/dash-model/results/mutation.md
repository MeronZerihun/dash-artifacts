Mutation testing: 20000 trials (seed 2026), 2 households, 2013-08; 14896 (linear) and 14896 (tree) hashed operations per bill.

| Mutation                 |  Trials |  Outputs | Changed,refused |     Same,refused |  Same,released | Changed,released |
|--------------------------|---------|----------|-----------------|------------------|----------------|------------|
| change opcode            |    6767 |    27068 |            2675 |            13775 |          10618 |          0 |
| swap operands            |    5554 |    22216 |            1329 |            10987 |           9900 |          0 |
| substitute operand       |    3999 |    15996 |            1764 |             7385 |           6847 |          0 |
| perturb public constant  |     408 |     1632 |             226 |              182 |           1224 |          0 |
| skip instruction         |    3272 |    13088 |            1056 |             6727 |           5305 |          0 |
| all                      |   20000 |    80000 |            7050 |            39056 |          33894 |          0 |

Changed/Same: whether the mutation changed the output's value. Same,released: the
output does not depend on the mutated instruction. Changed,released must be 0.
[DASH] mutation testing: no manipulated output was released
