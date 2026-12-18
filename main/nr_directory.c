// City FM public directory client. No TLS on ESP32-C3: only public HTTP endpoints.
#include "nr_directory.h"
#include <errno.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/time.h>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nr_app.h"
#include "nr_city.h"
#include "nr_http.h"
#include "nr_player.h"
#include "nr_station.h"
#include "nr_store.h"

static const char *TAG="nr_city";
#define HTTP_CAP 10240
static volatile nr_dir_state_t s_state=NR_DIR_IDLE;
static volatile bool s_need;
static uint16_t s_city;
static bool s_have;
static volatile bool s_auto=true;
static bool s_auto_guess;
static char s_msg[48]="正在定位本地城市";
static char *s_buf;
static TaskHandle_t s_task;

static void set_state(nr_dir_state_t st,const char *msg) { s_state=st; if(msg) snprintf(s_msg,sizeof s_msg,"%s",msg); }
nr_dir_state_t nr_directory_state(void){return s_state;}
const char *nr_directory_message(void){return s_msg;}
bool nr_directory_has_city(void){return s_have;}
uint16_t nr_directory_city(void){return s_city;}

static int http_get(const char *host,const char *path,char *out,size_t cap){
    struct hostent *he=gethostbyname(host); if(!he||!he->h_addr_list[0])return -1;
    int fd=socket(AF_INET,SOCK_STREAM,0); if(fd<0)return -1;
    struct timeval tv={.tv_sec=8,.tv_usec=0}; setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof tv); setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&tv,sizeof tv);
    struct sockaddr_in a={.sin_family=AF_INET,.sin_port=htons(80),.sin_addr=*(struct in_addr*)he->h_addr_list[0]};
    if(connect(fd,(struct sockaddr*)&a,sizeof a)!=0){close(fd);return -1;}
    char req[640]; int n=snprintf(req,sizeof req,"GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: CityFM/1.0\r\nAccept: */*\r\nConnection: close\r\n\r\n",path,host);
    if(n<=0||n>=(int)sizeof req||write(fd,req,n)!=n){close(fd);return -1;}
    size_t have=0; while(have<cap-1){int r=read(fd,out+have,cap-1-have); if(r>0){have+=r;continue;} if(r<0&&errno==EINTR)continue; break;} close(fd);
    out[have]=0; if(have<32)return -1;
    nr_http_head_t h; size_t hl=nr_http_head_scan(out,have,cap); if(!hl||hl==SIZE_MAX||!nr_http_head_parse(out,hl,&h))return -1;
    if(h.status!=200)return -1;
    if(h.chunked){
        nr_chunker_t ck; nr_chunker_init(&ck);
        const uint8_t *in=(const uint8_t *)out+hl; size_t inlen=have-hl, used=0;
        while(inlen){
            const size_t before=inlen, room_before=HTTP_CAP-1-used;
            size_t room=room_before;
            // Compacting in place is safe: decoded output can never overtake
            // unread framed input (the original body starts after the header).
            nr_chunker_feed(&ck,&in,&inlen,(uint8_t*)out+used,&room);
            used+=room_before-room;
            if(ck.state==NR_CK_BAD||used>=HTTP_CAP)return -1;
            if(inlen==before)break;
        }
        if(ck.state!=NR_CK_DONE)return -1;
        out[used]=0; return (int)used;
    }
    memmove(out,out+hl,have-hl+1); return (int)(have-hl);
}

static void urlenc(char *dst,size_t cap,const char *s){size_t u=0; while(*s&&u+4<cap){unsigned char c=(unsigned char)*s++; if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.')dst[u++]=c; else {snprintf(dst+u,cap-u,"%%%02X",c);u+=3;}} dst[u]=0;}

static bool json_copy(const char *at,char *out,size_t cap){
    if(!at)return false;
    const char *p=at; size_t n=0;
    while(*p&&*p!='"'){unsigned char c=(unsigned char)*p++; if(c=='\\'&&*p){c=(unsigned char)*p++;} if(n+1<cap)out[n++]=(char)c;}
    out[n]=0; return *p=='"';
}
static const char *json_field(const char *start,const char *key,char *out,size_t cap){
    char pat[48]; snprintf(pat,sizeof pat,"\"%s\":\"",key); const char *p=strstr(start,pat); if(!p)return NULL;
    return json_copy(p+strlen(pat),out,cap)?p:NULL;
}
static bool local_city(void){
    int n=http_get("ip-api.com","/json/?fields=status,country,regionName,city&lang=zh-CN",s_buf,HTTP_CAP); if(n<=0)return false;
    char city[48]; if(!json_field(s_buf,"city",city,sizeof city))return false;
    int i=nr_city_find(city); ESP_LOGI(TAG,"IP city=%s idx=%d",city,i);
    if(i>=0){s_city=(uint16_t)i;s_have=true;s_auto_guess=true;set_state(NR_DIR_WORKING,"已定位 · 正在搜索本地电台");return true;} return false;
}

static bool add_from_url(const char *name,const char *raw,uint8_t cat){
    char url[224]; if(!raw||!*raw||!name||!*name)return false;
    if(!strncmp(raw,"https://lhttp.qtfm.cn/",22)||!strncmp(raw,"https://lhttp-hw.qtfm.cn/",25)||!strncmp(raw,"https://lhttp.qingting.fm/",26)){
        const char *p=strstr(raw,"/live/"); if(!p)return false; snprintf(url,sizeof url,"http://lhttp.qingting.fm%s",p);
    }else if(!strncmp(raw,"http://",7))snprintf(url,sizeof url,"%s",raw);
    else return false;
    if(!strstr(url,".mp3")&&!strstr(url,"mp3")&&!strstr(url,"/64k"))return false;
    return nr_station_add(name,url,cat);
}
static bool fetch_query(const char *query,uint8_t cat){
    char enc[192],path[512]; urlenc(enc,sizeof enc,query);
    snprintf(path,sizeof path,"/json/stations/search?countrycode=CN&name=%s&codec=MP3&hidebroken=true&order=clickcount&reverse=true&limit=6",enc);
    const char *hosts[]={"de1.api.radio-browser.info","fi1.api.radio-browser.info"};
    int n=-1; for(int i=0;i<2;i++){n=http_get(hosts[i],path,s_buf,HTTP_CAP); if(n>2)break;}
    ESP_LOGI(TAG,"directory query=%s http_len=%d first=%02x",query,n,n>0?(unsigned char)s_buf[0]:0);
    if(n<=2)return false;
    if(n<2||s_buf[0]!='[')return false;
    // Stream-parse only the two strings we need. Building a full cJSON tree
    // from a 7KB RadioBrowser answer needs far more RAM than this radio has.
    const char *p=s_buf+1;
    while(nr_station_count<NR_STATION_MAX&&(p=json_field(p,"name",(char[80]){0},80))){
        char name[80]; json_field(p,"name",name,sizeof name); const char *u=json_field(p,"url_resolved",(char[224]){0},224); if(!u)break;
        char url[224]; json_field(p,"url_resolved",url,sizeof url); p=u+1;
        bool added=add_from_url(name,url,cat);
        ESP_LOGI(TAG,"station candidate '%s' added=%d count=%u",name,added,(unsigned)nr_station_count);
    }
    return true;
}
static bool fetch_catalog(void){
    nr_station_clear();
    (void)fetch_query(NR_CITIES[s_city].query,NR_CAT_NEWS);
    unsigned local=nr_station_count;
    // Small cities often have only one local stream. Fill remaining slots with
    // clearly named provincial stations that are receivable in the province.
    if(nr_station_count<8){
        const char *p=NR_CITIES[s_city].province; char prov[48]; snprintf(prov,sizeof prov,"%s",p);
        static const char *suf[]={"维吾尔自治区","壮族自治区","回族自治区","自治区","省","市"}; 
        for(unsigned i=0;i<sizeof suf/sizeof suf[0];++i){size_t a=strlen(prov),b=strlen(suf[i]);if(a>b&&!strcmp(prov+a-b,suf[i])){prov[a-b]=0;break;}}
        if(strcmp(prov,NR_CITIES[s_city].query)&&*prov)(void)fetch_query(prov,NR_CAT_WORLD);
    }
    ESP_LOGI(TAG,"city=%s local=%u total=%u heap=%u",NR_CITIES[s_city].name,local,(unsigned)nr_station_count,(unsigned)esp_get_free_heap_size());
    return nr_station_count>0;
}
static void worker(void *arg){
    (void)arg; 
    while(!nr_app_wifi_connected())vTaskDelay(pdMS_TO_TICKS(250));
    vTaskDelay(pdMS_TO_TICKS(500));
    nr_player_start(); // idempotent: retry if config-portal memory prevented early start
    if(s_auto&&!s_have){set_state(NR_DIR_WORKING,"正在定位本地城市"); (void)local_city(); s_auto=false;}
    for(;;){
        if(!nr_app_wifi_connected()){vTaskDelay(pdMS_TO_TICKS(300));continue;}
        if(!s_have){set_state(NR_DIR_NOCITY,"请选择城市");vTaskDelay(pdMS_TO_TICKS(200));continue;}
        set_state(NR_DIR_WORKING,"正在搜索本地电台"); s_need=false;
        bool ok=fetch_catalog();
        if(ok){set_state(NR_DIR_READY,"OK 收听 · 上/下换台");nr_app_set_station(0);}
        else if(s_auto_guess){
            // Public-IP geolocation can be wrong (VPN, carrier NAT). If the
            // guessed city has no usable station, start from the saved/default
            // city instead of stranding the user on an empty page.
            s_auto_guess=false;s_auto=false;int d=nr_city_find("韶关市");s_city=d>=0?(uint16_t)d:0;s_have=true;continue;
        }
        else {nr_station_clear();set_state(NR_DIR_EMPTY,"暂无公开源 · 上下换城");}
        while(!s_need){if(!nr_app_wifi_connected()){s_need=true;} vTaskDelay(pdMS_TO_TICKS(250));}
    }
}
void nr_directory_start(void){
    nr_station_clear(); int16_t v=-1; if(nr_store_load_city(&v)==ESP_OK&&v>=0&&v<NR_CITY_COUNT){s_city=(uint16_t)v;s_have=true;}
    if(!s_have){int d=nr_city_find("韶关市");s_city=d>=0?(uint16_t)d:0;s_have=true;s_auto_guess=true;}
    s_buf=heap_caps_malloc(HTTP_CAP,MALLOC_CAP_8BIT); if(!s_buf){set_state(NR_DIR_ERROR,"内存不足，无法搜索");return;}
    s_need=true; if(xTaskCreate(worker,"nr_city",4608,NULL,3,&s_task)!=pdPASS){set_state(NR_DIR_ERROR,"无法启动电台目录");}
}
void nr_directory_request_refresh(void){s_need=true;}
void nr_directory_select(int delta){
    if(s_state==NR_DIR_WORKING)return;
    if(!s_have){s_have=true;s_auto=false;}
    int i=(int)s_city+delta; if(i<0)i=NR_CITY_COUNT-1; if(i>=NR_CITY_COUNT)i=0;
    s_city=(uint16_t)i; s_auto=false;s_auto_guess=false; nr_station_clear(); nr_player_stop(); (void)nr_store_save_city(s_city); s_need=true; set_state(NR_DIR_WORKING,"正在搜索本地电台");
}
