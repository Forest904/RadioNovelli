#include "core/wifi.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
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
    assert(strstr(config,"psk=\"abc\\\"\\\\$123\"\n"));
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
    assert(!state.networks[0].supported && !state.networks[1].supported);
    assert(!strcmp(state.networks[3].ssid,"One") && state.networks[3].signal==-42);
    assert(state.networks[3].supported && state.networks[4].supported);
    assert(wifi_decode_ssid("Caff\\xc3\\xa8",&n));
    assert(!strcmp(n.hex,"43616666c3a8"));
    assert(wifi_decode_ssid("A",&n) && !strcmp(n.hex,"41"));
    puts("Wi-Fi parser/security contract passed");
    return 0;
}
