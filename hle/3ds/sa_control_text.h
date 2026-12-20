#ifndef SA_CONTROL_TEXT_H
#define SA_CONTROL_TEXT_H
/* sa_control_text.h - PS2 prompt tokens to Nintendo 3DS labels in the game's own HUD text.
 * Adapted from RESA-3DS (hle/3ds/sa_control_text.h by Epic0522, PS2RC License v1.2). Differences for this port: the
 * lowrider right-stick help is left alone (this port does not remap the lowrider buttons to the stick), the
 * "Press ~A~" prefix shorthand is not needed (our labels are plain nouns) and the L3/R3 tokens read as L3/R3. */
#include <stddef.h>
#include <string.h>
static inline int sa_control_case_equal(const char*a,const char*b,size_t n)
{
    for(size_t i=0;i<n;++i){unsigned x=(unsigned char)a[i],y=(unsigned char)b[i];
        if(x>='A'&&x<='Z')x+='a'-'A';if(y>='A'&&y<='Z')y+='a'-'A';if(x!=y)return 0;}
    return 1;
}
/* Font-entry conversion: keep native style/number/string tags intact. */
static inline const char*sa_control_label(char token,int menu)
{
    switch(token){
    case 'A':return "L3"; /* lowercase a is a script parameter */
    case 'C':case 'c':return "R3";
    case 'X':case 'x':return "A";
    case 'O':case 'o':return "X";
    case 'Q':case 'q':return menu?"Y":"B";
    case 'T':case 't':return menu?"B":"Y";
    case 'K':case 'k':return "L";
    case 'J':case 'j':return "R";
    case 'M':case 'm':return "ZL";
    case 'V':case 'v':return "ZR";
    case 'U':case 'u':return "D-PAD UP";
    case 'D':case 'd':return "D-PAD DOWN";
    case '<':return "D-PAD LEFT";
    case '>':return "D-PAD RIGHT";
    default:return NULL;
    }
}
static inline int sa_control_text(char*out,size_t cap,const char*in,size_t length,int menu)
{
    /* Replace the whole native loading warning, including its PS2 controller
     * clause. Width and draw wrappers both consume this same replacement. */
    static const char *load_messages[]={
        "Loading data. Do not remove memory card (8MB) (for PlayStation#2), controller, or reset/switch off the console.",
        "Loading Mission Pack Game. Do not remove memory card (8MB) (for PlayStation#2), controller, or reset/switch off the console."
    };
    static const char load_warning[]="Loading. Do not remove the SD card or turn off the Nintendo 3DS system.";
    for(unsigned j=0;j<sizeof load_messages/sizeof load_messages[0];++j)
        if(strlen(load_messages[j])==length && sa_control_case_equal(in,load_messages[j],length)){
            if(sizeof load_warning>cap)return 0;
            memcpy(out,load_warning,sizeof load_warning);return 1;
        }
    if(menu){
        /* Only exact native footer strings: never suppress mission/tutorial text. */
        const char*hidden[]={"~u~~d~~<~~>~ Move","~u~~d~ Move","~<~~>~ Adjust","~u~~d~~<~~>~ Adjust","Controller"};
        for(unsigned j=0;j<sizeof hidden/sizeof hidden[0];++j)
            if(strlen(hidden[j])==length&&sa_control_case_equal(in,hidden[j],length)){
                if(!cap)return 0;out[0]=0;return 1;
            }
        const char*short_in[]={"~M~~V~ Zoom in/out","~u~~d~~<~~>~ Scroll","~<~~>~ Scroll"};
        const char*short_out[]={"ZL/ZR ZOOM","D-PAD SCROLL","LEFT/RIGHT SCROLL"};
        for(unsigned j=0;j<3;++j)if(strlen(short_in[j])==length&&sa_control_case_equal(in,short_in[j],length)){
            size_t n=strlen(short_out[j]);if(n>=cap)return 0;memcpy(out,short_out[j],n+1);return 1;
        }
    }
    size_t at=0;int changed=0;
    for(size_t i=0;i<length;){
        const char*label=NULL;size_t take=1;
        if(i+3<=length&&in[i]=='~'&&in[i+2]=='~'){
            label=sa_control_label(in[i+1],menu);if(label)take=3;
        }
        if(!label){
            if(i+17<=length&&sa_control_case_equal(in+i,"left analog stick",17)){label="CIRCLE PAD";take=17;}
            else if(i+18<=length&&sa_control_case_equal(in+i,"right analog stick",18)){label="C-STICK";take=18;}
        }
        if(!label){
            static const char *from[]={", controller, or reset/switch off the console."," in MEMORY CARD slot 1","MEMORY CARD slot 1","memory card (8MB) (for PlayStation#2)","PlayStation#2","memory card (8MB) (for PlayStation~r~2)","memory card (8MB) (for PlayStation 2)","memory card (8MB)","memory card","PlayStation~r~2","PlayStation 2","PS2"};
            static const char *to[]={" or turn off the Nintendo 3DS system.","","SD card","SD card","Nintendo 3DS","SD card","SD card","SD card","SD card","Nintendo 3DS","Nintendo 3DS","3DS"};
            for(unsigned j=0;j<sizeof(from)/sizeof(*from);++j){size_t len=strlen(from[j]);
                if(i+len<=length&&sa_control_case_equal(in+i,from[j],len)){label=to[j];take=len;break;}}
        }
        size_t n=label?strlen(label):1;if(at+n>=cap)return 0;
        if(label){memcpy(out+at,label,n);changed=1;}else out[at]=in[i];
        at+=n;i+=take;
    }
    out[at]=0;return changed;
}
#endif
