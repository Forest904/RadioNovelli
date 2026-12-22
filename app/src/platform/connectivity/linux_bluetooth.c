#define _POSIX_C_SOURCE 200809L
#include "src/platform/connectivity/linux_bluetooth.h"
#include "src/platform/storage/persistent_state.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <sys/wait.h>
#include <unistd.h>
#define ADAPTER "/org/bluez/hci0"
#define AGENT "/org/radio4g/PairingAgent"
static uint64_t clock_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return (uint64_t)t.tv_sec*1000+t.tv_nsec/1000000; }
static DBusMessage *message(const char *dest,const char *path,const char *interface,const char *method)
{ return dbus_message_new_method_call(dest,path,interface,method); }
static DBusMessage *exchange(linux_bluetooth_t *l,DBusMessage *m,unsigned timeout,atomic_bool *cancel)
{
    if(!m) return NULL;
    dbus_message_set_auto_start(m,false);
    DBusPendingCall *pending=NULL;
    bool sent=dbus_connection_send_with_reply(l->bus,m,&pending,(int)timeout);
    dbus_message_unref(m);
    if(!sent || !pending) return NULL;
    uint64_t end=clock_ms()+timeout;
    while(!dbus_pending_call_get_completed(pending) && clock_ms()<end && !atomic_load(cancel)) {
        if(!dbus_connection_read_write_dispatch(l->bus,25)) break;
    }
    DBusMessage *reply=NULL;
    if(dbus_pending_call_get_completed(pending) && !atomic_load(cancel)) reply=dbus_pending_call_steal_reply(pending);
    else dbus_pending_call_cancel(pending);
    dbus_pending_call_unref(pending);
    return reply;
}
static bool successful(DBusMessage *r,const char *method)
{
    if(!r) return false;
    bool ok=dbus_message_get_type(r)==DBUS_MESSAGE_TYPE_METHOD_RETURN;
    const char *error=dbus_message_get_error_name(r);
    /* These outcomes are already the requested cleanup state. */
    if(error && ((!strcmp(method,"RegisterAgent") && !strcmp(error,"org.bluez.Error.AlreadyExists")) ||
        (!strcmp(method,"CancelPairing") && (!strcmp(error,"org.bluez.Error.DoesNotExist") || !strcmp(error,"org.freedesktop.DBus.Error.UnknownObject"))) ||
        (!strcmp(method,"Disconnect") && (!strcmp(error,"org.bluez.Error.NotConnected") || !strcmp(error,"org.freedesktop.DBus.Error.UnknownObject"))))) ok=true;
    if(!ok) fprintf(stderr,"BT_DBUS method=%s error=%s\n",method,error?error:"invalid reply");
    dbus_message_unref(r); return ok;
}
static bool trust_paired(linux_bluetooth_t *l,const char *path,atomic_bool *cancel)
{
    DBusMessage *m=message(l->owner,path,"org.freedesktop.DBus.Properties","Set");
    if(!m) return false;
    const char *interface="org.bluez.Device1",*property="Trusted";
    dbus_bool_t trusted=TRUE;
    DBusMessageIter args,value;
    dbus_message_iter_init_append(m,&args);
    if(!dbus_message_iter_append_basic(&args,DBUS_TYPE_STRING,&interface) ||
       !dbus_message_iter_append_basic(&args,DBUS_TYPE_STRING,&property) ||
       !dbus_message_iter_open_container(&args,DBUS_TYPE_VARIANT,DBUS_TYPE_BOOLEAN_AS_STRING,&value) ||
       !dbus_message_iter_append_basic(&value,DBUS_TYPE_BOOLEAN,&trusted) ||
       !dbus_message_iter_close_container(&args,&value)) {
        dbus_message_unref(m); return false;
    }
    return successful(exchange(l,m,3000,cancel),"SetTrusted");
}
static DBusHandlerResult agent(DBusConnection *bus,DBusMessage *m,void *context)
{
    linux_bluetooth_t *l=context;
    if(!dbus_message_has_interface(m,"org.bluez.Agent1") || dbus_message_get_type(m)!=DBUS_MESSAGE_TYPE_METHOD_CALL) return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
    const char *method=dbus_message_get_member(m),*device=NULL,*uuid=NULL;
    DBusMessageIter it;
    if(dbus_message_iter_init(m,&it) && dbus_message_iter_get_arg_type(&it)==DBUS_TYPE_OBJECT_PATH) {
        dbus_message_iter_get_basic(&it,&device);
        if(dbus_message_iter_next(&it) && dbus_message_iter_get_arg_type(&it)==DBUS_TYPE_STRING) dbus_message_iter_get_basic(&it,&uuid);
    }
    bool owner=dbus_message_get_sender(m) && !strcmp(l->owner,dbus_message_get_sender(m));
    bool ok=bt_agent_allows(l->owner,dbus_message_get_sender(m),l->selected,device,method,uuid,l->pairing,l->cancel && atomic_load(l->cancel));
    if(owner && (!strcmp(method,"Cancel") || !strcmp(method,"Release"))) { ok=true; l->pairing=false; if(!strcmp(method,"Release")) l->registered=false; }
    DBusMessage *r=ok?dbus_message_new_method_return(m):dbus_message_new_error(m,"org.bluez.Error.Rejected","Only selected local Just Works pairing is supported");
    if(r) { dbus_connection_send(bus,r,NULL); dbus_message_unref(r); }
    return DBUS_HANDLER_RESULT_HANDLED;
}
static bool connection(linux_bluetooth_t *l,atomic_bool *cancel)
{
    if(l->bus && dbus_connection_get_is_connected(l->bus)) return true;
    if(l->bus) { dbus_connection_close(l->bus); dbus_connection_unref(l->bus); l->bus=NULL; }
    l->registered=false; l->pairing_pending=false; l->owner[0]=0;
    DBusError error=DBUS_ERROR_INIT;
    /* Explicit socket: no autolaunch, no activation of unowned services. */
    l->bus=dbus_connection_open_private(l->address,&error);
    if(!l->bus) { dbus_error_free(&error); return false; }
    dbus_connection_set_exit_on_disconnect(l->bus,false);
    /* dbus_bus_register has an implicit long timeout. Bound authentication
     * and Hello with the same cancellable pending-call loop as other IO. */
    DBusMessage *hello=exchange(l,message(DBUS_SERVICE_DBUS,DBUS_PATH_DBUS,DBUS_INTERFACE_DBUS,"Hello"),1000,cancel);
    const char *unique=NULL;
    bool registered=hello && dbus_message_get_type(hello)==DBUS_MESSAGE_TYPE_METHOD_RETURN &&
        dbus_message_get_args(hello,NULL,DBUS_TYPE_STRING,&unique,DBUS_TYPE_INVALID) &&
        unique[0]==':' && dbus_validate_bus_name(unique,NULL) &&
        dbus_bus_set_unique_name(l->bus,unique);
    if(hello) dbus_message_unref(hello);
    if(!registered) { dbus_connection_close(l->bus); dbus_connection_unref(l->bus); l->bus=NULL; return false; }
    static const DBusObjectPathVTable vtable={.message_function=agent};
    return dbus_connection_register_object_path(l->bus,AGENT,&vtable,l);
}
static bool owner(linux_bluetooth_t *l,const char *name,char *out,size_t size,atomic_bool *cancel)
{
    DBusMessage *m=message(DBUS_SERVICE_DBUS,DBUS_PATH_DBUS,DBUS_INTERFACE_DBUS,"GetNameOwner");
    dbus_message_append_args(m,DBUS_TYPE_STRING,&name,DBUS_TYPE_INVALID);
    DBusMessage *r=exchange(l,m,750,cancel); const char *value=NULL;
    bool ok=r && dbus_message_get_type(r)==DBUS_MESSAGE_TYPE_METHOD_RETURN &&
        dbus_message_get_args(r,NULL,DBUS_TYPE_STRING,&value,DBUS_TYPE_INVALID) &&
        value[0]==':' && strlen(value)<size && dbus_validate_bus_name(value,NULL);
    if(ok) snprintf(out,size,"%s",value);
    if(r) dbus_message_unref(r);
    return ok;
}
static bool readable_name(const char *value,const char *address)
{
    char normalized[96]; snprintf(normalized,sizeof(normalized),"%s",value);
    for(char *p=normalized;*p;p++) if(*p=='-') *p=':';
    return value[strspn(value," \t\r\n")] && strcasecmp(normalized,address);
}
static void properties(DBusMessageIter *array,bt_device_t *d,bool *powered,bool *discovering)
{
    char alias[96]="",name[96]="";
    DBusMessageIter entries; dbus_message_iter_recurse(array,&entries);
    while(dbus_message_iter_get_arg_type(&entries)==DBUS_TYPE_DICT_ENTRY) {
        DBusMessageIter entry,v; const char *key;
        dbus_message_iter_recurse(&entries,&entry); dbus_message_iter_get_basic(&entry,&key);
        dbus_message_iter_next(&entry); dbus_message_iter_recurse(&entry,&v);
        int type=dbus_message_iter_get_arg_type(&v);
        if(type==DBUS_TYPE_BOOLEAN) {
            dbus_bool_t b; dbus_message_iter_get_basic(&v,&b);
            if(!strcmp(key,"Powered")) *powered=b;
            if(!strcmp(key,"Discovering")) *discovering=b;
            if(!strcmp(key,"Paired")) d->paired=b;
            if(!strcmp(key,"Connected")) d->connected=b;
            if(!strcmp(key,"ServicesResolved")) d->resolved=b;
        } else if(type==DBUS_TYPE_STRING) {
            const char *s; dbus_message_iter_get_basic(&v,&s);
            if(!strcmp(key,"Address")) snprintf(d->address,sizeof(d->address),"%s",s);
            if(!strcmp(key,"Alias")) snprintf(alias,sizeof(alias),"%s",s);
            if(!strcmp(key,"Name")) snprintf(name,sizeof(name),"%s",s);
        } else if(type==DBUS_TYPE_ARRAY && !strcmp(key,"UUIDs")) {
            DBusMessageIter uuids; dbus_message_iter_recurse(&v,&uuids);
            while(dbus_message_iter_get_arg_type(&uuids)==DBUS_TYPE_STRING) {
                const char *uuid; dbus_message_iter_get_basic(&uuids,&uuid);
                if(!strcmp(uuid,BT_SINK_UUID)) d->sink=true;
                dbus_message_iter_next(&uuids);
            }
        }
        dbus_message_iter_next(&entries);
    }
    /* Resolve only after Address, Name and Alias have all been read. */
    const char *chosen=readable_name(alias,d->address)?alias:readable_name(name,d->address)?name:"";
    snprintf(d->name,sizeof(d->name),"%s",chosen);
}
static bool snapshot(void *context,bt_state_t *s,atomic_bool *cancel)
{
    linux_bluetooth_t *l=context; l->cancel=cancel;
    if(!connection(l,cancel)) return false;
    char bluez[128],bluealsa[128];
    if(!owner(l,"org.bluez",bluez,sizeof(bluez),cancel) || !owner(l,"org.bluealsa",bluealsa,sizeof(bluealsa),cancel)) return false;
    if(strcmp(bluez,l->owner)) { l->registered=false; snprintf(l->owner,sizeof(l->owner),"%s",bluez); }
    DBusMessage *r=exchange(l,message(l->owner,"/","org.freedesktop.DBus.ObjectManager","GetManagedObjects"),1000,cancel);
    if(!r || !dbus_message_has_signature(r,"a{oa{sa{sv}}}")) { if(r) dbus_message_unref(r); return false; }
    DBusMessageIter root,objects; dbus_message_iter_init(r,&root); dbus_message_iter_recurse(&root,&objects);
    bool powered=false;
    while(dbus_message_iter_get_arg_type(&objects)==DBUS_TYPE_DICT_ENTRY) {
        DBusMessageIter object,interfaces; const char *path;
        dbus_message_iter_recurse(&objects,&object); dbus_message_iter_get_basic(&object,&path);
        dbus_message_iter_next(&object); dbus_message_iter_recurse(&object,&interfaces);
        while(dbus_message_iter_get_arg_type(&interfaces)==DBUS_TYPE_DICT_ENTRY) {
            DBusMessageIter interface; const char *name; bt_device_t d={0};
            dbus_message_iter_recurse(&interfaces,&interface); dbus_message_iter_get_basic(&interface,&name); dbus_message_iter_next(&interface);
            if((!strcmp(path,ADAPTER) && !strcmp(name,"org.bluez.Adapter1")) ||
                (!strncmp(path,ADAPTER "/dev_",strlen(ADAPTER "/dev_")) && !strcmp(name,"org.bluez.Device1"))) {
                snprintf(d.path,sizeof(d.path),"%s",path); properties(&interface,&d,&powered,&s->discovering);
                if(!strcmp(name,"org.bluez.Device1")) bt_upsert(s,&d);
            }
            dbus_message_iter_next(&interfaces);
        }
        dbus_message_iter_next(&objects);
    }
    dbus_message_unref(r);
    DBusMessage *m=message(bluealsa,"/org/bluealsa","org.freedesktop.DBus.Properties","Get");
    const char *manager="org.bluealsa.Manager1",*profiles="Profiles";
    dbus_message_append_args(m,DBUS_TYPE_STRING,&manager,DBUS_TYPE_STRING,&profiles,DBUS_TYPE_INVALID);
    r=exchange(l,m,1000,cancel);
    bool source_only=false;
    if(r && dbus_message_has_signature(r,"v")) {
        DBusMessageIter variant,values; dbus_message_iter_init(r,&root); dbus_message_iter_recurse(&root,&variant);
        if(dbus_message_iter_get_arg_type(&variant)==DBUS_TYPE_ARRAY) {
            dbus_message_iter_recurse(&variant,&values);
            if(dbus_message_iter_get_arg_type(&values)==DBUS_TYPE_STRING) {
                const char *profile; dbus_message_iter_get_basic(&values,&profile);
                source_only=!strcmp(profile,"A2DP-source") && !dbus_message_iter_next(&values);
            }
        }
    }
    if(r) dbus_message_unref(r);
    if(!source_only) return false;
    /* BlueALSA 4.3.1 uses ObjectManager, not the old GetPCMs API. */
    r=exchange(l,message(bluealsa,"/org/bluealsa","org.freedesktop.DBus.ObjectManager","GetManagedObjects"),1000,cancel);
    if(!r || !dbus_message_has_signature(r,"a{oa{sa{sv}}}")) { if(r) dbus_message_unref(r); return false; }
    dbus_message_iter_init(r,&root); dbus_message_iter_recurse(&root,&objects);
    while(dbus_message_iter_get_arg_type(&objects)==DBUS_TYPE_DICT_ENTRY) {
        DBusMessageIter object,interfaces; const char *pcm;
        dbus_message_iter_recurse(&objects,&object); dbus_message_iter_get_basic(&object,&pcm); (void)pcm;
        dbus_message_iter_next(&object); dbus_message_iter_recurse(&object,&interfaces);
        while(dbus_message_iter_get_arg_type(&interfaces)==DBUS_TYPE_DICT_ENTRY) {
            DBusMessageIter interface,props; const char *name,*device="",*transport="",*mode="";
            dbus_message_iter_recurse(&interfaces,&interface); dbus_message_iter_get_basic(&interface,&name);
            dbus_message_iter_next(&interface); dbus_message_iter_recurse(&interface,&props);
            while(dbus_message_iter_get_arg_type(&props)==DBUS_TYPE_DICT_ENTRY) {
            DBusMessageIter p,v; const char *key;
            dbus_message_iter_recurse(&props,&p); dbus_message_iter_get_basic(&p,&key); dbus_message_iter_next(&p); dbus_message_iter_recurse(&p,&v);
            int type=dbus_message_iter_get_arg_type(&v);
            if(type==DBUS_TYPE_STRING || type==DBUS_TYPE_OBJECT_PATH) {
                const char *value; dbus_message_iter_get_basic(&v,&value);
                if(!strcmp(key,"Device")) device=value;
                if(!strcmp(key,"Transport")) transport=value;
                if(!strcmp(key,"Mode")) mode=value;
            }
                dbus_message_iter_next(&props);
            }
            int i=bt_find(s,device);
            if(!strcmp(name,"org.bluealsa.PCM1") && i>=0 && !strcmp(transport,"A2DP-source") && !strcmp(mode,"sink")) s->devices[i].pcm=true;
            dbus_message_iter_next(&interfaces);
        }
        dbus_message_iter_next(&objects);
    }
    dbus_message_unref(r); s->available=powered; return true;
}
static bool command(void *context,const char *path,const char *method,unsigned timeout,atomic_bool *cancel)
{
    linux_bluetooth_t *l=context; l->cancel=cancel;
    if(!connection(l,cancel) || !l->owner[0]) return false;
    if(!strcmp(method,"CancelPairing") && !l->pairing_pending) return true;
    const char *agent_path=AGENT;
    if(!strcmp(method,"Pair") && !l->registered) {
        const char *capability="NoInputNoOutput";
        DBusMessage *m=message(l->owner,"/org/bluez","org.bluez.AgentManager1","RegisterAgent");
        dbus_message_append_args(m,DBUS_TYPE_OBJECT_PATH,&agent_path,DBUS_TYPE_STRING,&capability,DBUS_TYPE_INVALID);
        if(!successful(exchange(l,m,2000,cancel),"RegisterAgent")) return false;
        l->registered=true;
    }
    bool adapter=!strcmp(method,"StartDiscovery") || !strcmp(method,"StopDiscovery") || !strcmp(method,"RemoveDevice");
    DBusMessage *m=message(l->owner,adapter?ADAPTER:path,adapter?"org.bluez.Adapter1":"org.bluez.Device1",method);
    if(!strcmp(method,"RemoveDevice")) dbus_message_append_args(m,DBUS_TYPE_OBJECT_PATH,&path,DBUS_TYPE_INVALID);
    if(!strcmp(method,"ConnectProfile")) { const char *uuid=BT_SINK_UUID; dbus_message_append_args(m,DBUS_TYPE_STRING,&uuid,DBUS_TYPE_INVALID); }
    l->pairing=!strcmp(method,"Pair"); snprintf(l->selected,sizeof(l->selected),"%s",l->pairing?path:"");
    DBusMessage *reply=exchange(l,m,timeout,cancel);
    if(!strcmp(method,"Pair")) {
        const char *error=reply?dbus_message_get_error_name(reply):NULL;
        l->pairing_pending=!reply || (error && (!strcmp(error,DBUS_ERROR_NO_REPLY) || !strcmp(error,DBUS_ERROR_DISCONNECTED)));
    }
    bool ok=successful(reply,method);
    if(ok && !strcmp(method,"Pair")) ok=trust_paired(l,path,cancel);
    if(ok && (!strcmp(method,"Pair") || !strcmp(method,"RemoveDevice") || !strcmp(method,"ConnectProfile")) &&
       access("/persist/radio4g-layout",R_OK)==0) {
        const char *id=strstr(path,"/dev_");
        char address[18]={0};
        if(id && strlen(id+5)==17) {
            for(unsigned i=0;i<17;++i) address[i]=id[5+i]=='_'?':':id[5+i];
            if(radio_persist_begin()) {
                pid_t child=fork(); int status=0;
                if(child==0) {
                    execl("/usr/bin/radio4g-data","radio4g-data","save",address,
                          !strcmp(method,"RemoveDevice")?"remove":"select",(char *)NULL);
                    _exit(127);
                }
                bool stored=child>0 && waitpid(child,&status,0)==child && WIFEXITED(status) && WEXITSTATUS(status)==0;
                radio_persist_published(stored);
                bool ended=radio_persist_end();
                stored=stored && ended && persist_result_success(radio_persist_last_result());
                printf("U27_BOND_SAVE committed=%u\n",stored);
                if(!stored) ok=false;
            } else ok=false;
        } else ok=false;
    }
    if(!strcmp(method,"CancelPairing") && ok) l->pairing_pending=false;
    l->pairing=false; l->selected[0]=0; return ok;
}
static void close_io(void *context)
{
    linux_bluetooth_t *l=context;
    /* Disconnecting this private bus unregisters only this agent and drops
     * only this discovery session. BlueZ, bonds and ACL connections survive. */
    if(l->bus) { dbus_connection_close(l->bus); dbus_connection_unref(l->bus); }
    memset(l,0,sizeof(*l));
}
bt_io_t linux_bluetooth_io(linux_bluetooth_t *l)
{ memset(l,0,sizeof(*l)); l->address="unix:path=/run/dbus/system_bus_socket"; return (bt_io_t){l,snapshot,command,close_io}; }
