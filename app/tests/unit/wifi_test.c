#include "src/core/connectivity/wifi.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(int argc,char **argv)
{
    wifi_network_t n={.supported=true}; char config[512];
    assert(wifi_decode_ssid("Office\\x20WiFi",&n));
    assert(!strcmp(n.ssid,"Office WiFi") && !strcmp(n.hex,"4f66666963652057694669"));
    assert(!wifi_decode_ssid("",&n));
    assert(!wifi_decode_ssid("bad\\x00ssid",&n));
    assert(!wifi_decode_ssid("bad\\x0",&n));
    assert(!wifi_decode_ssid("bad\\",&n));
    assert(!wifi_decode_ssid("bad\\n",&n));
    assert(!wifi_decode_ssid("012345678901234567890123456789012",&n));
    assert(wifi_decode_ssid("test\\\"\\\\$(touch nope)",&n));
    assert(wifi_config(config,sizeof(config),&n,"abc\"\\$123"));
    assert(strstr(config,"psk=f8afb921ff449813289f1090cfb97fe9793ca549d1c73b830e51db30e31c8681\n"));
    assert(strstr(config,"proto=RSN\npairwise=CCMP\ngroup=CCMP\n"));
    assert(!wifi_config(config,20,&n,"abcdefgh"));
    assert(!wifi_password_valid("1234567"));
    assert(!wifi_password_valid("1234\n678"));
    char longpass[65]; memset(longpass,'a',64); longpass[64]=0;
    assert(!wifi_password_valid(longpass)); longpass[63]=0; assert(wifi_password_valid(longpass));
    strcpy(n.hex,"12\n34"); assert(!wifi_config(config,sizeof(config),&n,"abcdefgh"));
    char results[]="bssid / frequency / signal level / flags / ssid\n"
        "00:11:22:33:44:55\t2412\t-62\t[WPA2-PSK-CCMP][ESS]\tOne\n"
        "00:11:22:33:44:56\t5180\t-42\t[WPA2-PSK-CCMP][ESS]\tOne\n"
        "00:11:22:33:44:57\t2412\t-20\t[WPA2-EAP-CCMP][ESS]\tCorp\n"
        "00:11:22:33:44:58\t2412\t-21\t[ESS]\tOpen\n"
        "00:11:22:33:44:59\t2412\t-30\t[WPA2-PSK-CCMP][ESS]\t\n"
        "00:11:22:33:44:60\t2412\t-50\t[WPA2-PSK+SAE-CCMP][ESS]\tMixed\n";
    wifi_state_t state={0}; wifi_parse_scan(results,&state);
    assert(state.count==5);
    assert(!strcmp(state.networks[2].ssid,"Rete nascosta"));
    assert(!state.networks[2].supported && !state.networks[2].hex[0]);
    assert(state.networks[0].supported && state.networks[1].supported);
    assert(state.networks[0].security==WIFI_EAP && state.networks[1].security==WIFI_OPEN);
    assert(!strcmp(state.networks[3].ssid,"One") && state.networks[3].signal==-42);
    assert(state.networks[3].supported && state.networks[4].supported);
    assert(wifi_decode_ssid("Caff\\xc3\\xa8",&n));
    assert(!strcmp(n.hex,"43616666c3a8"));
    assert(wifi_decode_ssid("A",&n) && !strcmp(n.hex,"41"));
    char extended[WIFI_CONFIG_SIZE];
    for(unsigned s=0;s<WIFI_UNSUPPORTED;++s) {
        n=(wifi_network_t){.supported=true,.security=s}; assert(wifi_decode_ssid("Test",&n));
        const char *password=s==WIFI_OPEN || s==WIFI_OWE?"":s==WIFI_WEP?"abcde":"correct-horse";
        strcpy(n.identity,"user@example.test"); strcpy(n.domain,"example.test"); strcpy(n.certificate,"test-ca");
        assert(wifi_config(extended,sizeof(extended),&n,password));
        if(s==WIFI_SAE || s==WIFI_OWE || s==WIFI_EAP3) assert(strstr(extended,"ieee80211w=2"));
        if(s==WIFI_OWE) assert(strstr(extended,"owe_only=1") && !strstr(extended,"key_mgmt=NONE"));
        if(wifi_is_enterprise(&n)) {
            assert(strstr(extended,"ca_cert=") && strstr(extended,"domain_suffix_match="));
            n.domain[0]=0; assert(!wifi_config(extended,sizeof(extended),&n,password)); strcpy(n.domain,"example.test");
            strcpy(n.certificate,"../escape"); assert(!wifi_config(extended,sizeof(extended),&n,password)); strcpy(n.certificate,"test-ca");
        }
        assert(wifi_config(extended,sizeof(extended),&n,password));
        if(argc==2) {
            char path[512]; snprintf(path,sizeof(path),"%s/mode-%u.conf",argv[1],s);
            FILE *f=fopen(path,"w"); assert(f); assert(fputs(extended,f)>=0); assert(!fclose(f));
        }
    }
    n.security=WIFI_WPA2;
    memset(longpass,'a',64); longpass[64]=0;
    assert(wifi_config(extended,sizeof(extended),&n,longpass));
    assert(strstr(extended,"psk=aaaaaaaa") && !strstr(extended,"psk=\""));
    n.security=WIFI_SAE;
    assert(wifi_config(extended,sizeof(extended),&n,"a\"\\#b"));
    assert(strstr(extended,"sae_password=61225c2362\n"));
    assert(wifi_config(extended,sizeof(extended),&n,"x"));
    assert(!wifi_config(extended,sizeof(extended),&n,"line\nbreak"));
    for(unsigned method=0;method<=WIFI_TLS;++method) {
        n.security=WIFI_EAP; n.eap=method;
        assert(wifi_config(extended,sizeof(extended),&n,method==WIFI_TLS?"":"secret"));
        if(argc==2) {
            char path[512]; snprintf(path,sizeof(path),"%s/eap-%u.conf",argv[1],method);
            FILE *f=fopen(path,"w"); assert(f); assert(fputs(extended,f)>=0); assert(!fclose(f));
        }
    }
    n.security=WIFI_EAP; n.eap=WIFI_PEAP;
    strcpy(n.identity,"a\"\\#b");
    assert(wifi_config(extended,sizeof(extended),&n,"a\"\\#b"));
    assert(strstr(extended,"identity=61225c2362\n") && strstr(extended,"password=61225c2362\n"));
    if(argc==2) {
        char path[512]; snprintf(path,sizeof(path),"%s/escaped.conf",argv[1]);
        FILE *f=fopen(path,"w"); assert(f); assert(fputs(extended,f)>=0); assert(!fclose(f));
    }
    char reordered[]="00:11:22:33:44:55\t2412\t-40\t[ESS][WPA2-SAE+PSK-CCMP][MFPC]\tSame\n"
        "00:11:22:33:44:56\t2412\t-41\t[ESS]\tSame\n"
        "00:11:22:33:44:57\t2412\t-42\t[WPA2-SUITE-B-192-GCMP-256][ESS]\tSuite\n";
    wifi_parse_scan(reordered,&state); assert(state.count==3);
    assert(state.networks[0].security==WIFI_TRANSITION && state.networks[1].security==WIFI_OPEN);
    assert(!state.networks[2].supported);
    char legacy_eap[]="00:11:22:33:44:55\t2412\t-40\t[WPA-EAP-TKIP][ESS]\tLegacyCorp\n";
    wifi_parse_scan(legacy_eap,&state);
    assert(state.count==1 && !state.networks[0].supported && state.networks[0].security==WIFI_UNSUPPORTED);
    wifi_network_t unchanged=n;
    assert(!wifi_decode_ssid("bad\\x00",&n) && !memcmp(&n,&unchanged,sizeof(n)));
    n.security=WIFI_OPEN; memset(n.certificate,'x',sizeof(n.certificate));
    assert(!wifi_credentials_valid(&n,""));
    puts("Wi-Fi parser/security contract passed");
    return 0;
}
