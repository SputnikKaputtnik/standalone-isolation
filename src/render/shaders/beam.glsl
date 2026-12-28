struct Beam {
    vec4 place;  // the lamp; how far it reaches
    vec4 way;    // where it points; from how far off it grows weaker
    vec4 across; // with `up`: -1 to 1 over its beam a metre ahead; its picture's number from 1, or none (level.frag's)
    vec4 up;     // w: 1: its beam is square
    vec4 light;  // its colour in the air; how thick that is
    vec4 shape;  // the cosines to its rim and to where it is whole; how soft it is near the lamp; its shadow map's number, as level.frag's more.z
    vec4 map;    // where that begins; how far on the places are at which it is asked, another in each frame
};
