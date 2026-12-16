/*
in_psp.c - PSP input component
Copyright (C) 2021 Sergey Galushko

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
*/
#include "common.h"
#include "keydefs.h"
#include "input.h"
#include "client.h"
#include "platform/platform.h"

#if XASH_INPUT == INPUT_PSP
#include <pspctrl.h>

#define PSP_MAX_KEYS		(int)( sizeof( psp_keymap ) / sizeof( struct psp_keymap_s ))
#define PSP_EXT_KEY		PSP_CTRL_HOME
#define PSP_START_IDX		1
#define PSP_PITCH_RETURN_RATE	120.0f
#define PSP_AIM_CONE_DEG	18.0f
#define PSP_AIM_RANGE		1536.0f
#define PSP_AIM_SCAN_INTERVAL	0.100
#define PSP_AIM_SHORTLIST_MAX	32
#define PSP_AIM_HYSTERESIS_SEC	0.150
#define PSP_AIM_YAW_RATE	90.0f
#define PSP_AIM_PITCH_RATE	65.0f
#define PSP_AIM_DEADBAND_DEG	0.25f
#define PSP_AIM_MAX_DT		0.05f
#define PSP_AIM_LOS_TRACE_CAP	8
#define PSP_AIM_SCORE_HYST	1.5f

typedef struct
{
	int	entnum;
	float	score;
	float	dist;
	vec3_t	target_pos;
} psp_aim_candidate_t;

typedef enum
{
	PSP_GAME_NONE = 0,
	PSP_GAME_HOLD,
	PSP_GAME_IMPULSE,
	PSP_GAME_CROUCH_LATCH,
	PSP_GAME_MOUSELOOK
} psp_game_mode_t;

typedef enum
{
	PSP_OWNER_NONE = 0,
	PSP_OWNER_UI,
	PSP_OWNER_GAME,
	PSP_OWNER_EXT,
	PSP_OWNER_SUPPRESSED
} psp_btn_owner_t;

convar_t *psp_joy_dz_min;
convar_t *psp_joy_dz_max;
convar_t *psp_joy_cv_power;
convar_t *psp_joy_cv_expo;
convar_t *cl_psp_autoaim;

static struct psp_keymap_s
{
	unsigned int	srckey;
	int		ui_key;
	int		dstkey;
	psp_game_mode_t	game_mode;
	const char	*game_cmd;
	psp_btn_owner_t	owner;
	int		active_key;
} psp_keymap[] =
{
	{ PSP_CTRL_SELECT  , K_MODE_BUTTON , K_MODE_BUTTON , PSP_GAME_NONE        , NULL         , PSP_OWNER_NONE, 0 },
	{ PSP_CTRL_START   , K_START_BUTTON, K_START_BUTTON, PSP_GAME_NONE        , NULL         , PSP_OWNER_NONE, 0 },
	{ PSP_CTRL_UP      , K_UPARROW     , K_UPARROW     , PSP_GAME_IMPULSE     , "impulse 100", PSP_OWNER_NONE, 0 },
	{ PSP_CTRL_RIGHT   , K_RIGHTARROW  , K_RIGHTARROW  , PSP_GAME_IMPULSE     , "invnext"    , PSP_OWNER_NONE, 0 },
	{ PSP_CTRL_DOWN    , K_DOWNARROW   , K_DOWNARROW   , PSP_GAME_MOUSELOOK   , NULL         , PSP_OWNER_NONE, 0 },
	{ PSP_CTRL_LEFT    , K_LEFTARROW   , K_LEFTARROW   , PSP_GAME_IMPULSE     , "invprev"    , PSP_OWNER_NONE, 0 },
	{ PSP_CTRL_LTRIGGER, K_L1_BUTTON   , K_L1_BUTTON   , PSP_GAME_HOLD        , "+moveleft"  , PSP_OWNER_NONE, 0 },
	{ PSP_CTRL_RTRIGGER, K_R1_BUTTON   , K_R1_BUTTON   , PSP_GAME_HOLD        , "+moveright" , PSP_OWNER_NONE, 0 },
	{ PSP_CTRL_TRIANGLE, K_ENTER       , K_Y_BUTTON    , PSP_GAME_HOLD        , "+use"       , PSP_OWNER_NONE, 0 },
	{ PSP_CTRL_CIRCLE  , K_B_BUTTON    , K_B_BUTTON    , PSP_GAME_CROUCH_LATCH, "+duck"      , PSP_OWNER_NONE, 0 },
	{ PSP_CTRL_CROSS   , K_A_BUTTON    , K_A_BUTTON    , PSP_GAME_HOLD        , "+jump"      , PSP_OWNER_NONE, 0 },
	{ PSP_CTRL_SQUARE  , K_X_BUTTON    , K_X_BUTTON    , PSP_GAME_HOLD        , "+attack"    , PSP_OWNER_NONE, 0 },
};

static signed short		psp_joymap[256]; /* -32768 <> 32767 */
static unsigned int		psp_last_buttons = 0;
static signed short		psp_last_x = 0, psp_last_y = 0;
static qboolean			psp_crouch_latched = false;
static qboolean			psp_mouselook_active = false;
static qboolean			psp_last_mouselook = false;
static qboolean			psp_pitch_returning = false;
static qboolean			psp_return_has_expected = false;
static float			psp_expected_pitch = 0.0f;
static qboolean			psp_need_neutral_y = false;
static qboolean			psp_need_neutral_xy = false;
static qboolean			psp_was_gameplay = false;
static qboolean			psp_was_dead = false;
static qboolean			psp_was_view_owned = false;
static volatile qboolean	psp_power_reset_pending = false;
static float			psp_stick_x_norm = 0.0f;
static float			psp_stick_y_norm = 0.0f;
static psp_aim_candidate_t	psp_aim_shortlist[PSP_AIM_SHORTLIST_MAX];
static int			psp_aim_shortlist_count = 0;
static double			psp_aim_last_scan = -1.0;
static int			psp_aim_lock_ent = 0;
static double			psp_aim_lock_time = 0.0;

static float Platform_JoyAxisCompute( float axis, float deadzone_min, float deadzone_max, float power, float expo )
{
	float		abs_axis, fabs_axis, fcurve;
	float		scale, r_deadzone_max;
	qboolean	flip_axis = 0;

	expo = bound( 0.0f, expo, 1.0f );
	power = bound( 0.0f, power, 10.0f );
	deadzone_min = bound( 0.0f, deadzone_min, 127.0f );
	deadzone_max = bound( 0.0f, deadzone_max, 127.0f );

	// (-127) - (0) - (+127)
	abs_axis = axis - 128.0f;
	if( abs_axis < 0.0f )
	{
		abs_axis = -abs_axis - 1.0f;
		flip_axis = 1;
	}
	if( abs_axis <= deadzone_min ) return 0.0f;
	r_deadzone_max = 127.0f - deadzone_max;
	if( abs_axis >= r_deadzone_max ) return ( flip_axis ? -127.0f :  127.0f );

	scale = 127.0f / ( r_deadzone_max - deadzone_min );
	abs_axis -= deadzone_min;
	abs_axis *= scale;

	if( expo )
	{
		// x * ( x^power * expo + x * ( 1.0 - expo ))
		fabs_axis = abs_axis / 127.0f; // 0.0f - 1.0f
		fcurve = powf(fabs_axis, power) * expo + fabs_axis * (1.0f - expo);
		abs_axis = fabs_axis * fcurve * 127.0f;
	}

	return ( flip_axis ? -abs_axis :  abs_axis );
}

qboolean PSP_IsGameplayActive( void )
{
	return ( cls.key_dest == key_game &&
		cls.state == ca_active &&
		cls.signon == SIGNONS &&
		!cl.paused &&
		!cls.demoplayback &&
		!cl.background &&
		!cls.changelevel &&
		!cl.intermission );
}

qboolean PSP_IsMouseLookActive( void )
{
	return psp_mouselook_active;
}

qboolean PSP_IsPitchReturning( void )
{
	return psp_pitch_returning;
}

void Platform_NotifyPowerReset( void )
{
	psp_power_reset_pending = true;
}

static void PSP_ResetAimAssist( void )
{
	psp_aim_lock_ent = 0;
	psp_aim_lock_time = 0.0;
	psp_aim_last_scan = -1.0;
	psp_aim_shortlist_count = 0;
}

static void PSP_ZeroJoyAxes( qboolean reset_ui )
{
	if( reset_ui )
		Joy_AxisMotionEvent( 0, 0 );
	Joy_AxisMotionEvent( 1, 0 );
	Joy_AxisMotionEvent( 2, 0 );
	Joy_AxisMotionEvent( 3, 0 );
	IN_ResetLookSmoothing();
	psp_last_x = 0;
	psp_last_y = 0;
	psp_stick_x_norm = 0.0f;
	psp_stick_y_norm = 0.0f;
}

static void PSP_ClearGameplayLatch( void )
{
	if( psp_crouch_latched )
	{
		psp_crouch_latched = false;
		Key_EventFixed( K_B_BUTTON, false, "+duck" );
	}
}

static void PSP_ResetMouseLook( qboolean allow_pitch_return )
{
	psp_mouselook_active = false;
	psp_last_mouselook = false;
	psp_pitch_returning = allow_pitch_return ? true : false;
	psp_return_has_expected = false;
	psp_need_neutral_y = true;
	Joy_AxisMotionEvent( 1, 0 );
	Joy_AxisMotionEvent( 2, 0 );
	IN_ResetLookSmoothing();
	psp_last_y = 0;
}

static void PSP_ToggleMouseLook( void )
{
	psp_mouselook_active = !psp_mouselook_active;
	psp_last_mouselook = psp_mouselook_active;
	psp_need_neutral_y = true;
	Joy_AxisMotionEvent( 1, 0 );
	Joy_AxisMotionEvent( 2, 0 );
	IN_ResetLookSmoothing();
	psp_last_y = 0;

	if( psp_mouselook_active )
	{
		psp_pitch_returning = false;
		psp_return_has_expected = false;
	}
	else if( PSP_IsGameplayActive() && cl.local.health > 0 && !cl.intermission && cl.viewentity == ( cl.playernum + 1 ))
	{
		psp_pitch_returning = true;
		psp_return_has_expected = false;
	}
}

static void PSP_ReleaseButtonOwner( int i, qboolean still_held )
{
	struct psp_keymap_s *btn = &psp_keymap[i];

	switch( btn->owner )
	{
	case PSP_OWNER_UI:
		Key_Event( btn->active_key ? btn->active_key : btn->ui_key, false );
		break;
	case PSP_OWNER_EXT:
		Key_Event( K_AUX16 + i, false );
		break;
	case PSP_OWNER_GAME:
		if( btn->game_mode == PSP_GAME_HOLD || btn->game_mode == PSP_GAME_IMPULSE )
			Key_EventFixed( btn->dstkey, false, btn->game_cmd );
		else if( btn->srckey == PSP_CTRL_START )
			Key_Event( btn->dstkey, false );
		break;
	case PSP_OWNER_NONE:
	case PSP_OWNER_SUPPRESSED:
		break;
	}

	btn->active_key = 0;
	btn->owner = still_held ? PSP_OWNER_SUPPRESSED : PSP_OWNER_NONE;
}

static void PSP_ReleaseAllByOwner( psp_btn_owner_t target_owner, unsigned int buttons )
{
	int i;

	for( i = 0; i < PSP_MAX_KEYS; i++ )
	{
		if( psp_keymap[i].owner == target_owner )
			PSP_ReleaseButtonOwner( i, ( buttons & psp_keymap[i].srckey ) != 0 );
	}
}

void Platform_ClearInputStates( void )
{
	int i;

	PSP_ClearGameplayLatch();
	for( i = 0; i < PSP_MAX_KEYS; i++ )
	{
		if( psp_keymap[i].owner != PSP_OWNER_NONE && psp_keymap[i].owner != PSP_OWNER_SUPPRESSED )
			PSP_ReleaseButtonOwner( i, ( psp_last_buttons & psp_keymap[i].srckey ) != 0 );
	}

	psp_pitch_returning = false;
	psp_return_has_expected = false;
	if( cls.state != ca_active || cls.signon != SIGNONS || cls.changelevel || cl.background || cl.local.health <= 0 )
		psp_mouselook_active = false;
	psp_last_mouselook = psp_mouselook_active;
	psp_need_neutral_xy = true;
	psp_need_neutral_y = true;
	PSP_ResetAimAssist();
	PSP_ZeroJoyAxes( true );
}

static void PSP_HandleContextTransitions( unsigned int buttons )
{
	qboolean gameplay = PSP_IsGameplayActive();
	qboolean dead = ( gameplay && cl.local.health <= 0 );
	qboolean view_owned = ( gameplay && cl.viewentity == ( cl.playernum + 1 ));
	int i;

	if( psp_power_reset_pending )
	{
		psp_power_reset_pending = false;
		PSP_ClearGameplayLatch();
		for( i = 0; i < PSP_MAX_KEYS; i++ )
			PSP_ReleaseButtonOwner( i, ( buttons & psp_keymap[i].srckey ) != 0 );
		PSP_ResetMouseLook( false );
		PSP_ResetAimAssist();
		PSP_ZeroJoyAxes( true );
		psp_need_neutral_xy = true;
		psp_was_gameplay = gameplay;
		psp_was_dead = dead;
		psp_was_view_owned = view_owned;
		return;
	}

	if( psp_was_gameplay && !gameplay )
	{
		PSP_ClearGameplayLatch();
		PSP_ReleaseAllByOwner( PSP_OWNER_GAME, buttons );
		psp_pitch_returning = false;
		psp_return_has_expected = false;
		if( cls.state != ca_active || cls.signon != SIGNONS || cls.changelevel || cl.background )
		{
			psp_mouselook_active = false;
			psp_last_mouselook = false;
		}
		PSP_ResetAimAssist();
		PSP_ZeroJoyAxes( true );
		psp_need_neutral_xy = true;
		psp_need_neutral_y = true;
	}
	else if( !psp_was_gameplay && gameplay )
	{
		PSP_ReleaseAllByOwner( PSP_OWNER_UI, buttons );
		PSP_ZeroJoyAxes( true );
		psp_need_neutral_xy = true;
	}

	if( gameplay && !psp_was_dead && dead )
	{
		PSP_ClearGameplayLatch();
		PSP_ReleaseAllByOwner( PSP_OWNER_GAME, buttons );
		PSP_ResetMouseLook( false );
		PSP_ZeroJoyAxes( false );
		psp_need_neutral_xy = true;
	}

	if( gameplay && psp_was_view_owned && !view_owned )
	{
		PSP_ResetMouseLook( false );
		PSP_ZeroJoyAxes( false );
	}

	psp_was_gameplay = gameplay;
	psp_was_dead = dead;
	psp_was_view_owned = view_owned;
}

static void PSP_HandleButton( int i, unsigned int buttons, qboolean ext_held, qboolean gameplay )
{
	struct psp_keymap_s *btn = &psp_keymap[i];
	qboolean pressed = ( buttons & btn->srckey ) != 0;

	if( !pressed )
	{
		if( btn->owner != PSP_OWNER_NONE )
			PSP_ReleaseButtonOwner( i, false );
		return;
	}

	if( btn->owner == PSP_OWNER_SUPPRESSED )
		return;

	if( ext_held )
	{
		if( btn->owner == PSP_OWNER_GAME || btn->owner == PSP_OWNER_UI )
		{
			PSP_ReleaseButtonOwner( i, true );
			return;
		}
		if( btn->owner == PSP_OWNER_NONE )
		{
			btn->owner = PSP_OWNER_EXT;
			btn->active_key = K_AUX16 + i;
			Key_Event( btn->active_key, true );
		}
		return;
	}

	if( btn->owner == PSP_OWNER_EXT )
	{
		PSP_ReleaseButtonOwner( i, true );
		return;
	}

	if( btn->owner != PSP_OWNER_NONE )
		return;

	if( btn->srckey == PSP_CTRL_START )
	{
		btn->owner = gameplay ? PSP_OWNER_GAME : PSP_OWNER_UI;
		btn->active_key = K_START_BUTTON;
		Key_Event( K_START_BUTTON, true );
		return;
	}

	if( !gameplay )
	{
		btn->owner = PSP_OWNER_UI;
		btn->active_key = btn->ui_key;
		Key_Event( btn->ui_key, true );
		return;
	}

	switch( btn->game_mode )
	{
	case PSP_GAME_NONE:
		btn->owner = PSP_OWNER_SUPPRESSED;
		break;
	case PSP_GAME_HOLD:
	case PSP_GAME_IMPULSE:
		btn->owner = PSP_OWNER_GAME;
		btn->active_key = btn->dstkey;
		Key_EventFixed( btn->dstkey, true, btn->game_cmd );
		break;
	case PSP_GAME_CROUCH_LATCH:
		btn->owner = PSP_OWNER_GAME;
		btn->active_key = btn->dstkey;
		psp_crouch_latched = !psp_crouch_latched;
		Key_EventFixed( btn->dstkey, psp_crouch_latched, btn->game_cmd );
		break;
	case PSP_GAME_MOUSELOOK:
		btn->owner = PSP_OWNER_GAME;
		PSP_ToggleMouseLook();
		break;
	}
}

void Platform_RunEvents( void )
{
	int		i;
	SceCtrlData	buf;
	signed short	curr_X, curr_Y, eff_X, eff_Y;
	qboolean	ext_held, gameplay, gameplay_before_start, mouselook;

	if( sceCtrlPeekBufferPositive( &buf, 1 ) <= 0 )
	{
		if( psp_power_reset_pending )
			PSP_HandleContextTransitions( 0 );
		return;
	}

	psp_last_buttons = buf.Buttons;
	ext_held = ( buf.Buttons & PSP_EXT_KEY ) != 0;

	PSP_HandleContextTransitions( buf.Buttons );
	gameplay = PSP_IsGameplayActive();
	gameplay_before_start = gameplay;

	// Always resolve START first so UI/gameplay transitions apply to simultaneous buttons.
	PSP_HandleButton( PSP_START_IDX, buf.Buttons, ext_held, gameplay );
	PSP_HandleContextTransitions( buf.Buttons );
	gameplay = PSP_IsGameplayActive();
	if( gameplay != gameplay_before_start )
	{
		for( i = 0; i < PSP_MAX_KEYS; i++ )
		{
			if( i != PSP_START_IDX && ( buf.Buttons & psp_keymap[i].srckey ) && psp_keymap[i].owner == PSP_OWNER_NONE )
				psp_keymap[i].owner = PSP_OWNER_SUPPRESSED;
		}
	}

	for( i = 0; i < PSP_MAX_KEYS; i++ )
	{
		if( i == PSP_START_IDX )
			continue;
		PSP_HandleButton( i, buf.Buttons, ext_held, gameplay );
	}

	if( psp_joy_dz_min && ( FBitSet( psp_joy_dz_min->flags, FCVAR_CHANGED ) || FBitSet( psp_joy_dz_max->flags, FCVAR_CHANGED ) ||
		FBitSet( psp_joy_cv_power->flags, FCVAR_CHANGED ) || FBitSet( psp_joy_cv_expo->flags, FCVAR_CHANGED )))
	{
		for( i = 0; i < 256; i++ )
		{
			psp_joymap[i] = Platform_JoyAxisCompute( i, psp_joy_dz_min->value, psp_joy_dz_max->value, psp_joy_cv_power->value, psp_joy_cv_expo->value );
			psp_joymap[i] *= 256;
		}

		ClearBits( psp_joy_dz_min->flags, FCVAR_CHANGED );
		ClearBits( psp_joy_dz_max->flags, FCVAR_CHANGED );
		ClearBits( psp_joy_cv_power->flags, FCVAR_CHANGED );
		ClearBits( psp_joy_cv_expo->flags, FCVAR_CHANGED );
	}

	curr_X = psp_joymap[buf.Lx];
	curr_Y = psp_joymap[buf.Ly];

	if( !gameplay )
	{
		if( psp_last_x != curr_X )
		{
			Joy_AxisMotionEvent( 0, curr_X );
			psp_last_x = curr_X;
		}
		if( psp_last_y != curr_Y )
		{
			Joy_AxisMotionEvent( 1, curr_Y );
			psp_last_y = curr_Y;
		}
		return;
	}

	mouselook = psp_mouselook_active;
	if( mouselook != psp_last_mouselook )
	{
		Joy_AxisMotionEvent( 1, 0 );
		Joy_AxisMotionEvent( 2, 0 );
		IN_ResetLookSmoothing();
		psp_last_y = 0;
		psp_last_mouselook = mouselook;
		psp_need_neutral_y = ( curr_Y != 0 );
	}

	eff_X = curr_X;
	eff_Y = curr_Y;

	if( psp_need_neutral_xy )
	{
		if( curr_X == 0 && curr_Y == 0 )
		{
			psp_need_neutral_xy = false;
			psp_need_neutral_y = false;
		}
		else
		{
			eff_X = 0;
			eff_Y = 0;
		}
	}
	else if( psp_need_neutral_y )
	{
		if( curr_Y == 0 )
			psp_need_neutral_y = false;
		else
			eff_Y = 0;
	}

	if( psp_last_x != eff_X )
	{
		Joy_AxisMotionEvent( 3, eff_X );
		psp_last_x = eff_X;
	}

	if( psp_last_y != eff_Y )
	{
		Joy_AxisMotionEvent( mouselook ? 2 : 1, eff_Y );
		psp_last_y = eff_Y;
	}

	psp_stick_x_norm = (float)eff_X / 32767.0f;
	psp_stick_y_norm = (float)eff_Y / 32767.0f;
}

void PSP_ApplyMouseLookPitchReturn( float frametime, qboolean active, int input_override, float *cmd_pitch, qboolean manual_pitch )
{
	static int last_viewentity = -1;
	int player_ent = cl.playernum + 1;
	float pitch, max_step, step, pitchup, pitchdown;
	convar_t *cv_up, *cv_down;

	if( cl.viewentity != player_ent || ( last_viewentity != -1 && last_viewentity != cl.viewentity ))
	{
		if( psp_mouselook_active || psp_pitch_returning )
			PSP_ResetMouseLook( false );
		last_viewentity = cl.viewentity;
		return;
	}
	last_viewentity = cl.viewentity;

	if( !psp_pitch_returning )
		return;

	if( !active || !PSP_IsGameplayActive() || input_override || psp_mouselook_active || cl.local.health <= 0 || manual_pitch )
	{
		psp_pitch_returning = false;
		psp_return_has_expected = false;
		return;
	}

	pitch = anglemod( cl.viewangles[PITCH] );
	if( pitch > 180.0f )
		pitch -= 360.0f;

	if( psp_return_has_expected )
	{
		float err = anglemod( pitch - psp_expected_pitch );
		if( err > 180.0f )
			err -= 360.0f;
		if( fabsf( err ) > 0.05f )
		{
			psp_pitch_returning = false;
			psp_return_has_expected = false;
			return;
		}
	}

	if( fabsf( pitch ) <= 0.001f )
	{
		pitch = 0.0f;
		cl.viewangles[PITCH] = 0.0f;
		if( cmd_pitch )
			*cmd_pitch = 0.0f;
		psp_pitch_returning = false;
		psp_return_has_expected = false;
		return;
	}

	max_step = PSP_PITCH_RETURN_RATE * ( frametime > 0.0f ? frametime : 0.0f );
	step = bound( -max_step, -pitch, max_step );
	pitch += step;

	cv_up = Cvar_FindVar( "cl_pitchup" );
	cv_down = Cvar_FindVar( "cl_pitchdown" );
	pitchup = cv_up ? cv_up->value : 89.0f;
	pitchdown = cv_down ? cv_down->value : 89.0f;
	pitch = bound( -pitchup, pitch, pitchdown );

	cl.viewangles[PITCH] = pitch;
	if( cmd_pitch )
		*cmd_pitch = pitch;

	if( fabsf( pitch ) <= 0.001f )
	{
		cl.viewangles[PITCH] = 0.0f;
		if( cmd_pitch )
			*cmd_pitch = 0.0f;
		psp_pitch_returning = false;
		psp_return_has_expected = false;
	}
	else
	{
		psp_expected_pitch = pitch;
		psp_return_has_expected = true;
	}
}

static float PSP_AngleDiff( float target, float current )
{
	float d = anglemod( target ) - anglemod( current );
	if( d > 180.0f )
		d -= 360.0f;
	else if( d < -180.0f )
		d += 360.0f;
	return d;
}

static qboolean PSP_AimHasLOS( const vec3_t eye, const vec3_t target_pos, int target_entnum )
{
	pmtrace_t tr;

	if( !clgame.pmove || clgame.pmove->numphysent <= 0 )
		return false;

	tr = CL_TraceLine( (vec_t *)eye, (vec_t *)target_pos, PM_STUDIO_BOX );
	if( tr.fraction >= 1.0f )
		return true;
	if( tr.ent >= 0 && tr.ent < clgame.pmove->numphysent && clgame.pmove->physents[tr.ent].info == target_entnum )
		return true;
	return false;
}

static qboolean PSP_AimEvalEntity( const entity_state_t *state, const vec3_t eye, const vec3_t view_forward, psp_aim_candidate_t *out )
{
	const cl_entity_t *ent;
	vec3_t org, target_pos, delta, dir;
	float dist, cos_a, cone_deg, h;
	int target_contents;

	if( !state || state->number <= 0 || state->number >= clgame.maxEntities )
		return false;
	if( state->number == ( cl.playernum + 1 ))
		return false;
	if( !state->modelindex )
		return false;
	if( !FBitSet( state->eflags, EFLAG_PSP_HOSTILE ) || FBitSet( state->effects, EF_NODRAW ))
		return false;
	if( state->mins[2] == 0.0f && state->maxs[2] == 1.0f )
		return false;
	if( VectorIsNull( state->mins ) && VectorIsNull( state->maxs ))
		return false;

	ent = &clgame.entities[state->number];
	if( ent->curstate.messagenum == cl.parsecount )
		VectorCopy( ent->origin, org );
	else
		VectorCopy( state->origin, org );

	h = state->maxs[2] - state->mins[2];
	target_pos[0] = org[0] + 0.5f * ( state->mins[0] + state->maxs[0] );
	target_pos[1] = org[1] + 0.5f * ( state->mins[1] + state->maxs[1] );
	target_pos[2] = org[2] + 0.5f * ( state->mins[2] + state->maxs[2] ) + ( h > 0.0f ? 0.10f * h : 0.0f );

	VectorSubtract( target_pos, eye, delta );
	dist = VectorLength( delta );
	if( dist < 1.0f || dist > PSP_AIM_RANGE )
		return false;

	VectorScale( delta, 1.0f / dist, dir );
	cos_a = DotProduct( dir, view_forward );
	if( cos_a <= 0.0f )
		return false;

	cone_deg = RAD2DEG( acosf( bound( -1.0f, cos_a, 1.0f )));
	if( cone_deg > PSP_AIM_CONE_DEG )
		return false;

	target_contents = CL_PointContents( target_pos );
	if(( cl.local.waterlevel != 3 && target_contents <= CONTENTS_WATER && target_contents >= CONTENTS_LAVA ) ||
		( cl.local.waterlevel == 3 && target_contents == CONTENTS_EMPTY ))
		return false;

	out->entnum = state->number;
	out->dist = dist;
	out->score = cone_deg + dist * ( 4.0f / PSP_AIM_RANGE );
	VectorCopy( target_pos, out->target_pos );
	return true;
}

static void PSP_AimRebuildShortlist( const frame_t *frame, const vec3_t eye, const vec3_t view_forward )
{
	int i, j, insert_pos;
	psp_aim_candidate_t cand;

	psp_aim_shortlist_count = 0;

	for( i = 0; i < frame->num_entities; i++ )
	{
		const entity_state_t *state = &cls.packet_entities[( frame->first_entity + i ) % cls.num_client_entities];

		if( !PSP_AimEvalEntity( state, eye, view_forward, &cand ))
			continue;

		insert_pos = psp_aim_shortlist_count;
		for( j = 0; j < psp_aim_shortlist_count; j++ )
		{
			if( cand.score < psp_aim_shortlist[j].score )
			{
				insert_pos = j;
				break;
			}
		}

		if( insert_pos < PSP_AIM_SHORTLIST_MAX )
		{
			int move_end = psp_aim_shortlist_count;
			if( move_end >= PSP_AIM_SHORTLIST_MAX )
				move_end = PSP_AIM_SHORTLIST_MAX - 1;
			for( j = move_end; j > insert_pos; j-- )
				psp_aim_shortlist[j] = psp_aim_shortlist[j - 1];
			psp_aim_shortlist[insert_pos] = cand;
			if( psp_aim_shortlist_count < PSP_AIM_SHORTLIST_MAX )
				psp_aim_shortlist_count++;
		}
	}

	psp_aim_last_scan = host.realtime;
}

void PSP_ApplyAutoAim( float frametime, qboolean active, int input_override, float *cmd_angles )
{
	frame_t *frame;
	vec3_t eye, view_forward, delta;
	psp_aim_candidate_t locked_cand, best_cand;
	qboolean has_locked = false, has_best = false;
	float dt, stick_mag, stick_scale, horiz, desired_yaw, desired_pitch;
	float err_yaw, err_pitch, step_yaw = 0.0f, step_pitch = 0.0f;
	float pitch, pitchup, pitchdown;
	convar_t *cv_up, *cv_down;
	int i, los_checks;

	if( !cl_psp_autoaim || cl_psp_autoaim->value == 0.0f || !active || !PSP_IsGameplayActive() ||
		input_override || psp_pitch_returning || cl.local.health <= 0 || cl.viewentity != ( cl.playernum + 1 ) ||
		!clgame.entities || !cl.worldmodel || !clgame.pmove || VectorLength( cl.punchangle ) > 0.25f )
	{
		PSP_ResetAimAssist();
		return;
	}

	if( cl.maxclients > 1 )
	{
		const char *sv_aim_str = Info_ValueForKey( cl.serverinfo, "sv_aim" );
		if( sv_aim_str[0] && Q_atoi( sv_aim_str ) == 0 )
		{
			PSP_ResetAimAssist();
			return;
		}
	}

	frame = &cl.frames[cl.parsecountmod];
	if( !frame->valid || FBitSet( frame->clientdata.flags, FL_FROZEN ))
	{
		PSP_ResetAimAssist();
		return;
	}

	dt = bound( 0.0f, frametime, PSP_AIM_MAX_DT );
	if( dt <= 0.0f )
		return;

	VectorAdd( cl.simorg, cl.viewheight, eye );
	AngleVectors( cl.viewangles, view_forward, NULL, NULL );

	if( psp_aim_lock_ent > 0 )
	{
		for( i = 0; i < frame->num_entities; i++ )
		{
			const entity_state_t *state = &cls.packet_entities[( frame->first_entity + i ) % cls.num_client_entities];
			if( state->number == psp_aim_lock_ent )
			{
				if( PSP_AimEvalEntity( state, eye, view_forward, &locked_cand ) &&
					PSP_AimHasLOS( eye, locked_cand.target_pos, locked_cand.entnum ))
				{
					has_locked = true;
				}
				break;
			}
		}

		if( !has_locked )
			psp_aim_lock_ent = 0;
	}

	if( psp_aim_last_scan < 0.0 || psp_aim_last_scan > host.realtime || ( host.realtime - psp_aim_last_scan ) >= PSP_AIM_SCAN_INTERVAL )
		PSP_AimRebuildShortlist( frame, eye, view_forward );

	if( !has_locked || (( host.realtime - psp_aim_lock_time ) >= PSP_AIM_HYSTERESIS_SEC ) || psp_aim_lock_time > host.realtime )
	{
		los_checks = 0;
		for( i = 0; i < psp_aim_shortlist_count && los_checks < PSP_AIM_LOS_TRACE_CAP; i++ )
		{
			const entity_state_t *state = NULL;
			int k;

			for( k = 0; k < frame->num_entities; k++ )
			{
				const entity_state_t *s = &cls.packet_entities[( frame->first_entity + k ) % cls.num_client_entities];
				if( s->number == psp_aim_shortlist[i].entnum )
				{
					state = s;
					break;
				}
			}

			if( !state || !PSP_AimEvalEntity( state, eye, view_forward, &best_cand ))
				continue;

			los_checks++;
			if( PSP_AimHasLOS( eye, best_cand.target_pos, best_cand.entnum ))
			{
				has_best = true;
				break;
			}
		}

		if( has_best )
		{
			if( !has_locked )
			{
				locked_cand = best_cand;
				psp_aim_lock_ent = best_cand.entnum;
				psp_aim_lock_time = host.realtime;
				has_locked = true;
			}
			else if( best_cand.entnum != locked_cand.entnum && ( best_cand.score + PSP_AIM_SCORE_HYST ) < locked_cand.score )
			{
				locked_cand = best_cand;
				psp_aim_lock_ent = best_cand.entnum;
				psp_aim_lock_time = host.realtime;
			}
		}
	}

	if( !has_locked )
		return;

	stick_mag = fabsf( psp_stick_x_norm );
	if( psp_mouselook_active )
	{
		float sy = fabsf( psp_stick_y_norm );
		if( sy > stick_mag )
			stick_mag = sy;
	}

	stick_scale = bound( 0.0f, ( 0.85f - stick_mag ) / 0.70f, 1.0f );
	if( stick_scale <= 0.0f )
		return;

	VectorSubtract( locked_cand.target_pos, eye, delta );
	horiz = sqrtf( delta[0] * delta[0] + delta[1] * delta[1] );
	desired_yaw = ( horiz > 1e-3f ) ? RAD2DEG( atan2f( delta[1], delta[0] )) : cl.viewangles[YAW];
	desired_pitch = -RAD2DEG( atan2f( delta[2], horiz ));

	err_yaw = PSP_AngleDiff( desired_yaw, cl.viewangles[YAW] );
	err_pitch = PSP_AngleDiff( desired_pitch, cl.viewangles[PITCH] );

	if( fabsf( err_yaw ) > PSP_AIM_DEADBAND_DEG )
	{
		float max_yaw = PSP_AIM_YAW_RATE * dt * stick_scale * bound( 0.25f, fabsf( err_yaw ) / 2.0f, 1.0f );
		step_yaw = bound( -max_yaw, err_yaw, max_yaw );
	}

	if( fabsf( err_pitch ) > PSP_AIM_DEADBAND_DEG )
	{
		float max_pitch = PSP_AIM_PITCH_RATE * dt * stick_scale * bound( 0.25f, fabsf( err_pitch ) / 2.0f, 1.0f );
		step_pitch = bound( -max_pitch, err_pitch, max_pitch );
	}

	if( step_yaw == 0.0f && step_pitch == 0.0f )
		return;

	cl.viewangles[YAW] = anglemod( cl.viewangles[YAW] + step_yaw );
	if( cmd_angles )
		cmd_angles[YAW] = cl.viewangles[YAW];

	cv_up = Cvar_FindVar( "cl_pitchup" );
	cv_down = Cvar_FindVar( "cl_pitchdown" );
	pitchup = cv_up ? cv_up->value : 89.0f;
	pitchdown = cv_down ? cv_down->value : 89.0f;
	pitch = cl.viewangles[PITCH];
	if( pitch > 180.0f )
		pitch -= 360.0f;
	pitch = bound( -pitchup, pitch + step_pitch, pitchdown );

	cl.viewangles[PITCH] = pitch;
	if( cmd_angles )
		cmd_angles[PITCH] = pitch;
}

void Platform_GetMousePos( int *x, int *y )
{
	*x = *y = 0;
}

void Platform_SetMousePos( int x, int y )
{

}

void Platform_EnableTextInput( qboolean enable )
{

}

int Platform_JoyInit( int numjoy )
{
	int i;

	// set up cvars
	psp_joy_dz_min = Cvar_Get( "psp_joy_dz_min", "15", FCVAR_ARCHIVE, "joy deadzone min (0 - 127)" );
	psp_joy_dz_max = Cvar_Get( "psp_joy_dz_max", "0",  FCVAR_ARCHIVE, "joy deadzone max (0 - 127)" );
	psp_joy_cv_power = Cvar_Get( "psp_joy_cv_power", "2",  FCVAR_ARCHIVE, "joy curve power (0 - 10)" );
	psp_joy_cv_expo = Cvar_Get( "psp_joy_cv_expo", "0.5",  FCVAR_ARCHIVE, "joy curve expo (0 - 1.0)" );
	cl_psp_autoaim = Cvar_Get( "cl_psp_autoaim", "1", 0, "enable PSP single-stick aim assistance" );

	// set up the controller.
	sceCtrlSetSamplingCycle( 0 );
	sceCtrlSetSamplingMode( PSP_CTRL_MODE_ANALOG );

	// building a joystick map
	for ( i = 0; i < 256; i++ )
	{
		psp_joymap[i] = Platform_JoyAxisCompute( i, psp_joy_dz_min->value, psp_joy_dz_max->value, psp_joy_cv_power->value, psp_joy_cv_expo->value );
		psp_joymap[i] *= 256;
	}
	return 1;
}

void Platform_MouseMove( float *x, float *y )
{
	if( x ) *x = 0.0f;
	if( y ) *y = 0.0f;
}

void Platform_PreCreateMove( void )
{

}
#endif /* XASH_INPUT */
