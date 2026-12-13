#include "harness.h"
static school::Screen screen; static school::Keypad pad; static school::Fields fields;
int main(int argc,char**argv){ start(argc,argv);
 lv_obj_t*c=school::panel(lv_scr_act(),0,26,240,294,ui::theme.body);
 lv_obj_t*p=screen.open(c,true); school::menu(p,8,{{"Triangles","Right, any, special"},{"Circles θ 5√3 π²"},{"Señor ½ “ok”",""},{"a","b"},{"a","b"},{"a","b"},{"a","b"}},[](int){}); shot("1");
 p=screen.open(c); run(30);
 school::text(p,8,4,220,"Leave what you don't know blank.",&school_font_12,school::Ink::Muted);
 fields.open(p,24,116,{"Leg a","Leg b","Hypotenuse c","Angle A","Angle B"},1,nullptr);
 fields.set(0,"5√3"); fields.set(2,"10π",school::Ink::High); fields.select(1);
 pad.open(p,school::kNumberKeys,[](const char*k){printf("key %s\n",k);},school::kNumberPrimary); shot("2");
 keys({"7","√","Solve"});
 return failures; }
