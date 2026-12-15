// The larger drops below the rain hall's roof are simulated in both
// rainVS and the pool material. A new fall begins as the previous drop
// lands. Age zero places the expanding ripple at that exact point.
float drainRand(float n) {
    float x=frac(n*.1031);
    x*=x+33.33;
    return frac(x*(x+x));
}
struct RunoffDrop {
    float2 foot;
    float top,air,age,amount;
};
static const int outlets=93;
static const float2 poolCenter=float2(-50.26,6.05);
RunoffDrop roofDrain(int index,float time) {
    index=(index+outlets)%outlets;
    float u=(float(index)+.167+.659*drainRand(index+14.83))/outlets;
    float a=u*6.2831853;
    float2 radial=float2(cos(a),sin(a));
    float r=1.422+.076*sin(3.*a)+.029*sin(7.*a);
    RunoffDrop drop;
    drop.top=7.593+.363*radial.x+.061*sin(4.*a);
    drop.air=sqrt((drop.top-3.6)/4.905);
    drop.foot=poolCenter+(r-.017+.148*(drainRand(index+89.3)-.5))*radial*float2(1.,.86);
    drop.age=frac(drainRand(index+33.8)+time/drop.air)*drop.air;
    drop.amount=.37+.63*drainRand(index+183.4);
    return drop;
}
