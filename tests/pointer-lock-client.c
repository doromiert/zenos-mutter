#define _GNU_SOURCE
#include <wayland-client.h>
#include "xdg-shell.h"
#include "pointer-constraints.h"
#include <assert.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
static struct wl_display *display;
static struct wl_compositor *compositor;
static struct wl_shm *shm;
static struct wl_seat *seat;
static struct xdg_wm_base *wm;
static struct zwp_pointer_constraints_v1 *constraints;
static struct wl_surface *surface;
static struct zwp_locked_pointer_v1 *locked;
static void ping(void *data, struct xdg_wm_base *base, uint32_t serial) {xdg_wm_base_pong(base,serial);}
static const struct xdg_wm_base_listener wm_listener={ping};
static void registry_global(void *data, struct wl_registry *registry, uint32_t id, const char *name, uint32_t version) {
 if (!strcmp(name,"wl_compositor")) compositor=wl_registry_bind(registry,id,&wl_compositor_interface,4);
 if (!strcmp(name,"wl_shm")) shm=wl_registry_bind(registry,id,&wl_shm_interface,1);
 if (!strcmp(name,"wl_seat")) seat=wl_registry_bind(registry,id,&wl_seat_interface,1);
 if (!strcmp(name,"xdg_wm_base")) {wm=wl_registry_bind(registry,id,&xdg_wm_base_interface,1);xdg_wm_base_add_listener(wm,&wm_listener,NULL);}
 if (!strcmp(name,"zwp_pointer_constraints_v1")) constraints=wl_registry_bind(registry,id,&zwp_pointer_constraints_v1_interface,1);
}
static void removed(void *data, struct wl_registry *registry, uint32_t id) {}
static const struct wl_registry_listener registry_listener={registry_global,removed};
static void configure(void *data, struct xdg_surface *xdg, uint32_t serial) {
 static int attached;
 xdg_surface_ack_configure(xdg,serial);
 if (!attached) {
  int bytes=960*720*4,fd=memfd_create("pointer-gate-test",0);assert(fd>=0);assert(ftruncate(fd,bytes)==0);
  unsigned *pixels=mmap(NULL,bytes,PROT_WRITE,MAP_SHARED,fd,0);assert(pixels!=MAP_FAILED);
  for(int i=0;i<960*720;i++)pixels[i]=0xff333333;
  struct wl_shm_pool *pool=wl_shm_create_pool(shm,fd,bytes);
  struct wl_buffer *buffer=wl_shm_pool_create_buffer(pool,0,960,720,960*4,WL_SHM_FORMAT_XRGB8888);
  wl_surface_attach(surface,buffer,0,0);wl_surface_damage(surface,0,0,960,720);wl_surface_commit(surface);
  wl_shm_pool_destroy(pool);munmap(pixels,bytes);close(fd);attached=1;puts("READY");fflush(stdout);
 }
}
static const struct xdg_surface_listener surface_listener={configure};
static void got_lock(void *data,struct zwp_locked_pointer_v1 *pointer){puts("LOCKED");fflush(stdout);}
static void lost_lock(void *data,struct zwp_locked_pointer_v1 *pointer){puts("UNLOCKED");fflush(stdout);}
static const struct zwp_locked_pointer_v1_listener locked_listener={got_lock,lost_lock};
int main(void) {
 display=wl_display_connect(NULL);assert(display);
 struct wl_registry *registry=wl_display_get_registry(display);wl_registry_add_listener(registry,&registry_listener,NULL);wl_display_roundtrip(display);
 assert(compositor&&wm&&shm&&seat&&constraints);
 surface=wl_compositor_create_surface(compositor);struct xdg_surface *xdg=xdg_wm_base_get_xdg_surface(wm,surface);
 xdg_surface_add_listener(xdg,&surface_listener,NULL);struct xdg_toplevel *top=xdg_surface_get_toplevel(xdg);
 xdg_toplevel_set_title(top,"Private capture fixture");xdg_toplevel_set_app_id(top,"org.zenos.PointerFixture");xdg_toplevel_set_fullscreen(top,NULL);wl_surface_commit(surface);
 struct wl_pointer *pointer=wl_seat_get_pointer(seat);
 while(1) {
  wl_display_dispatch_pending(display);wl_display_flush(display);
  struct pollfd fds[2]={{wl_display_get_fd(display),POLLIN,0},{0,POLLIN,0}};
  if(poll(fds,2,100)<0)break;
  if(fds[0].revents&POLLIN)if(wl_display_dispatch(display)<0)break;
  if(fds[1].revents&POLLIN){char line[32];if(!fgets(line,sizeof(line),stdin))break;
   if(!strncmp(line,"lock",4)&&!locked){locked=zwp_pointer_constraints_v1_lock_pointer(constraints,surface,pointer,NULL,ZWP_POINTER_CONSTRAINTS_V1_LIFETIME_PERSISTENT);zwp_locked_pointer_v1_add_listener(locked,&locked_listener,NULL);}
   if(!strncmp(line,"unlock",6)&&locked){zwp_locked_pointer_v1_destroy(locked);locked=NULL;wl_display_roundtrip(display);puts("RELEASED");fflush(stdout);}
   if(!strncmp(line,"quit",4))break;
  }
 }
 if(locked)zwp_locked_pointer_v1_destroy(locked);wl_display_disconnect(display);return 0;
}
