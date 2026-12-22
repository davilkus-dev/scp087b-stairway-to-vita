// The real compiler back end (codegen_x86.cpp + tile.cpp) on hand-built IR, the shapes exprnode.cpp / stmtnode.cpp make.
#include "std.h"
#include "x86/codegen_x86.h"
static TNode *K(int v){return new TNode(IR_CONST,0,0,v);}
static TNode *Loc(int off){return new TNode(IR_MEM,new TNode(IR_LOCAL,0,0,off));}
static TNode *G(const char*n){return new TNode(IR_MEM,new TNode(IR_GLOBAL,0,0,string(n)));}
static void emit(const char*title,TNode*t){ cout<<"==== "<<title<<endl; Codegen_x86 g(cout,false); g.enter("",0); g.code(t); g.leave(0,0); }
int main(){
  emit("y = x / 2      (x local int)", new TNode(IR_MOVE,new TNode(IR_DIV,Loc(-4),K(2)),Loc(-8)));
  emit("y = x / 8", new TNode(IR_MOVE,new TNode(IR_DIV,Loc(-4),K(8)),Loc(-8)));
  emit("y = x / 3", new TNode(IR_MOVE,new TNode(IR_DIV,Loc(-4),K(3)),Loc(-8)));
  emit("y = x / n      (n a variable)", new TNode(IR_MOVE,new TNode(IR_DIV,Loc(-4),G("_vn")),Loc(-8)));
  emit("y = x Shl 33", new TNode(IR_MOVE,new TNode(IR_SHL,Loc(-4),K(33)),Loc(-8)));
  emit("If x# < 1.0 Then ...   (simple right operand)", new TNode(IR_JUMPF,new TNode(IR_FSETLT,G("_vx"),K(0x3f800000)),0,string("_else")));
  emit("If x# < a# + 1.0 Then ...   (right operand needs more registers)", new TNode(IR_JUMPF,new TNode(IR_FSETLT,G("_vx"),new TNode(IR_FADD,G("_va"),K(0x3f800000))),0,string("_else")));
}
