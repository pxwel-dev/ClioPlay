/* Native read-only presentation. No model mutation, queries, routing or
 * permission changes. The active snapshot is the single ETA authority. */
#ifndef CLIO_NATIVE_INTELLIGENCE_UI_H
#define CLIO_NATIVE_INTELLIGENCE_UI_H
static int native_outlook_advisory(char*out,unsigned cap,const struct WxrSummary*w){
 static const char*const labels[]={"","Rain","Heavy rain","Snow","Ice risk ahead","Severe storm","Dense fog","Strong winds"};
 if(!w->outlook_kind||w->outlook_kind>=sizeof(labels)/sizeof(labels[0]))return 0;
 copystr(out,cap,ui_tr(labels[w->outlook_kind]));appendstr(out,cap,"  (");
 if(w->outlook_ds<300u)appendstr(out,cap,ui_tr("Now"));
 else{appendstr(out,cap,"~");append_eta(out,cap,w->outlook_ds);}
 appendstr(out,cap,")");return 1;
}
static int native_hud_outlook(char*out,unsigned cap,u32 now){
 struct WxrSummary w;out[0]=0;return forecast_route_outlook_at(now,&w)&&native_outlook_advisory(out,cap,&w);
}
#endif
