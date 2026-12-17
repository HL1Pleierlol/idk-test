/***
*
*	Copyright (c) 1996-2002, Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "weapons.h"
#include "nodes.h"
#include "player.h"
#include "gamerules.h"
#include "explode.h"

#define CROWBAR_BODYHIT_VOLUME 128
#define CROWBAR_WALLHIT_VOLUME 512

LINK_ENTITY_TO_CLASS( weapon_crowbar, CCrowbar )

enum crowbar_e
{
	CROWBAR_IDLE = 0,
	CROWBAR_DRAW,
	CROWBAR_HOLSTER,
	CROWBAR_ATTACK1HIT,
	CROWBAR_ATTACK1MISS,
	CROWBAR_ATTACK2MISS,
	CROWBAR_ATTACK2HIT,
	CROWBAR_ATTACK3MISS,
#if !CROWBAR_IDLE_ANIM	
	CROWBAR_ATTACK3HIT
#else
	CROWBAR_ATTACK3HIT,
	CROWBAR_IDLE2,
	CROWBAR_IDLE3
#endif
};

static float g_flCrowbarHoldStart = 0.0f;
static float g_flLastSpinHit = 0.0f;
static BOOL g_bCrowbarRocketJump = FALSE;

void CCrowbar::Spawn()
{
	Precache();
	m_iId = WEAPON_CROWBAR;
	SET_MODEL( ENT( pev ), "models/w_crowbar.mdl" );
	m_iClip = -1;

	FallInit();
}

void CCrowbar::Precache( void )
{
	PRECACHE_MODEL( "models/v_crowbar.mdl" );
	PRECACHE_MODEL( "models/w_crowbar.mdl" );
	PRECACHE_MODEL( "models/p_crowbar.mdl" );
	PRECACHE_SOUND( "weapons/cbar_hit1.wav" );
	PRECACHE_SOUND( "weapons/cbar_hit2.wav" );
	PRECACHE_SOUND( "weapons/cbar_hitbod1.wav" );
	PRECACHE_SOUND( "weapons/cbar_hitbod2.wav" );
	PRECACHE_SOUND( "weapons/cbar_hitbod3.wav" );
	PRECACHE_SOUND( "weapons/cbar_miss1.wav" );

	m_usCrowbar = PRECACHE_EVENT( 1, "events/crowbar.sc" );
}

int CCrowbar::GetItemInfo( ItemInfo *p )
{
	p->pszName = STRING( pev->classname );
	p->pszAmmo1 = NULL;
	p->iMaxAmmo1 = -1;
	p->pszAmmo2 = NULL;
	p->iMaxAmmo2 = -1;
	p->iMaxClip = WEAPON_NOCLIP;
	p->iSlot = 0;
	p->iPosition = 0;
	p->iId = WEAPON_CROWBAR;
	p->iWeight = CROWBAR_WEIGHT;
	return 1;
}

int CCrowbar::AddToPlayer( CBasePlayer *pPlayer )
{
	if( CBasePlayerWeapon::AddToPlayer( pPlayer ) )
	{
		MESSAGE_BEGIN( MSG_ONE, gmsgWeapPickup, NULL, pPlayer->pev );
			WRITE_BYTE( m_iId );
		MESSAGE_END();
		return TRUE;
	}
	return FALSE;
}

BOOL CCrowbar::Deploy()
{
	g_flCrowbarHoldStart = 0.0f;
	g_bCrowbarRocketJump = FALSE;
	return DefaultDeploy( "models/v_crowbar.mdl", "models/p_crowbar.mdl", CROWBAR_DRAW, "crowbar" );
}

void CCrowbar::Holster( int skiplocal )
{
	g_flCrowbarHoldStart = 0.0f;
	g_bCrowbarRocketJump = FALSE;
	m_pPlayer->m_flNextAttack = UTIL_WeaponTimeBase() + 0.5f;
	SendWeaponAnim( CROWBAR_HOLSTER );
}

void FindHullIntersection( const Vector &vecSrc, TraceResult &tr, float *mins, float *maxs, edict_t *pEntity )
{
	int		i, j, k;
	float		distance;
	float		*minmaxs[2] = {mins, maxs};
	TraceResult	tmpTrace;
	Vector		vecHullEnd = tr.vecEndPos;
	Vector		vecEnd;

	distance = 1e6f;

	vecHullEnd = vecSrc + ( ( vecHullEnd - vecSrc ) * 2.0f );
	UTIL_TraceLine( vecSrc, vecHullEnd, dont_ignore_monsters, pEntity, &tmpTrace );
	if( tmpTrace.flFraction < 1.0f )
	{
		tr = tmpTrace;
		return;
	}

	for( i = 0; i < 2; i++ )
	{
		for( j = 0; j < 2; j++ )
		{
			for( k = 0; k < 2; k++ )
			{
				vecEnd.x = vecHullEnd.x + minmaxs[i][0];
				vecEnd.y = vecHullEnd.y + minmaxs[j][1];
				vecEnd.z = vecHullEnd.z + minmaxs[k][2];

				UTIL_TraceLine( vecSrc, vecEnd, dont_ignore_monsters, pEntity, &tmpTrace );
				if( tmpTrace.flFraction < 1.0f )
				{
					float thisDistance = ( tmpTrace.vecEndPos - vecSrc ).Length();
					if( thisDistance < distance )
					{
						tr = tmpTrace;
						distance = thisDistance;
					}
				}
			}
		}
	}
}

void CCrowbar::SecondaryAttack()
{
#if !CLIENT_DLL
	Vector vecExplode = m_pPlayer->pev->origin - Vector( 0, 0, 24 );
	float flSavedTakeDamage = m_pPlayer->pev->takedamage;
	m_pPlayer->pev->takedamage = DAMAGE_NO;
	ExplosionCreate( vecExplode, pev->angles, m_pPlayer->edict(), 80, TRUE );
	m_pPlayer->pev->takedamage = flSavedTakeDamage;

	UTIL_MakeVectors( m_pPlayer->pev->v_angle );
	Vector vecJump = gpGlobals->v_forward * 350.0f;
	vecJump.z = 650.0f;
	m_pPlayer->pev->velocity = m_pPlayer->pev->velocity + vecJump;
	m_pPlayer->pev->flags &= ~FL_ONGROUND;
	g_bCrowbarRocketJump = TRUE;
#endif

	SendWeaponAnim( CROWBAR_ATTACK2HIT );
	m_pPlayer->SetAnimation( PLAYER_ATTACK1 );
	m_flNextSecondaryAttack = UTIL_WeaponTimeBase() + 1.2f;
	m_flNextPrimaryAttack = GetNextAttackDelay( 0.3f );
}

void CCrowbar::PrimaryAttack()
{
	if( g_flCrowbarHoldStart == 0.0f )
	{
		g_flCrowbarHoldStart = gpGlobals->time;
	}

	if( !Swing( 1 ) )
	{
#if !CLIENT_DLL
		SetThink( &CCrowbar::SwingAgain );
		pev->nextthink = gpGlobals->time + 0.1f;
#endif
	}
}

void CCrowbar::ItemPostFrame( void )
{
#if !CLIENT_DLL
	if( g_bCrowbarRocketJump )
	{
		if( m_pPlayer->pev->flags & FL_ONGROUND )
		{
			g_bCrowbarRocketJump = FALSE;
		}
		else
		{
			UTIL_MakeVectors( m_pPlayer->pev->v_angle );
			Vector vecWish = g_vecZero;

			if( m_pPlayer->pev->button & IN_FORWARD )
				vecWish = vecWish + gpGlobals->v_forward;
			if( m_pPlayer->pev->button & IN_BACK )
				vecWish = vecWish - gpGlobals->v_forward;
			if( m_pPlayer->pev->button & IN_MOVERIGHT )
				vecWish = vecWish + gpGlobals->v_right;
			if( m_pPlayer->pev->button & IN_MOVELEFT )
				vecWish = vecWish - gpGlobals->v_right;

			vecWish.z = 0;
			if( vecWish.Length() > 0.0f )
			{
				vecWish = vecWish.Normalize();
				m_pPlayer->pev->velocity.x += vecWish.x * 35.0f;
				m_pPlayer->pev->velocity.y += vecWish.y * 35.0f;
			}
		}
	}

	if( m_pPlayer->pev->button & IN_ATTACK )
	{
		if( g_flCrowbarHoldStart == 0.0f )
		{
			g_flCrowbarHoldStart = gpGlobals->time;
		}
		else if( gpGlobals->time - g_flCrowbarHoldStart > 0.4f )
		{
			m_pPlayer->pev->angles.y += 45.0f;
			m_pPlayer->pev->v_angle.y += 45.0f;
			m_pPlayer->pev->fixangle = 1;

			if( gpGlobals->time - g_flLastSpinHit > 0.12f )
			{
				g_flLastSpinHit = gpGlobals->time;
				SendWeaponAnim( CROWBAR_ATTACK1HIT );
				m_pPlayer->SetAnimation( PLAYER_ATTACK1 );
				EMIT_SOUND_DYN( ENT( m_pPlayer->pev ), CHAN_WEAPON, "weapons/cbar_miss1.wav", 1.0f, ATTN_NORM, 0, 120 );

				CBaseEntity *pTarget = NULL;
				while( ( pTarget = UTIL_FindEntityInSphere( pTarget, m_pPlayer->pev->origin, 96.0f ) ) != NULL )
				{
					if( pTarget == m_pPlayer )
						continue;

					if( pTarget->pev->takedamage != DAMAGE_NO )
					{
						Vector vecDir = ( pTarget->Center() - m_pPlayer->Center() ).Normalize();
						ClearMultiDamage();
						TraceResult tr;
						UTIL_TraceLine( m_pPlayer->Center(), pTarget->Center(), dont_ignore_monsters, ENT( m_pPlayer->pev ), &tr );
						pTarget->TraceAttack( m_pPlayer->pev, 9999.0f, vecDir, &tr, DMG_CLUB | DMG_ALWAYSGIB );
						ApplyMultiDamage( m_pPlayer->pev, m_pPlayer->pev );
					}
				}
			}
			return;
		}
	}
	else
	{
		g_flCrowbarHoldStart = 0.0f;
	}
#endif

	CBasePlayerWeapon::ItemPostFrame();
}

void CCrowbar::Smack()
{
	DecalGunshot( &m_trHit, BULLET_PLAYER_CROWBAR );
}

void CCrowbar::SwingAgain( void )
{
	Swing( 0 );
}

int CCrowbar::Swing( int fFirst )
{
	int fDidHit = FALSE;

	TraceResult tr;

	UTIL_MakeVectors( m_pPlayer->pev->v_angle );
	Vector vecSrc = m_pPlayer->GetGunPosition();
	Vector vecEnd = vecSrc + gpGlobals->v_forward * 44.0f;

	UTIL_TraceLine( vecSrc, vecEnd, dont_ignore_monsters, ENT( m_pPlayer->pev ), &tr );

#if !CLIENT_DLL
	if( tr.flFraction >= 1.0f )
	{
		UTIL_TraceHull( vecSrc, vecEnd, dont_ignore_monsters, head_hull, ENT( m_pPlayer->pev ), &tr );
		if( tr.flFraction < 1.0f )
		{
			CBaseEntity *pHit = CBaseEntity::Instance( tr.pHit );
			if( !pHit || pHit->IsBSPModel() )
				FindHullIntersection( vecSrc, tr, VEC_DUCK_HULL_MIN, VEC_DUCK_HULL_MAX, m_pPlayer->edict() );
			vecEnd = tr.vecEndPos;
		}
	}
#endif
	if( fFirst )
	{
		PLAYBACK_EVENT_FULL( FEV_NOTHOST, m_pPlayer->edict(), m_usCrowbar, 
		0.0f, g_vecZero, g_vecZero, 0, 0, 0,
		0, 0, 0 );
	}

	if( tr.flFraction >= 1.0f )
	{
		if( fFirst )
		{
			m_flNextPrimaryAttack = GetNextAttackDelay( 0.45f );
#if CROWBAR_IDLE_ANIM
			m_flTimeWeaponIdle = UTIL_WeaponTimeBase() + UTIL_SharedRandomFloat( m_pPlayer->random_seed, 10, 15 );
#endif
			m_pPlayer->SetAnimation( PLAYER_ATTACK1 );
		}
	}
	else
	{
		switch( ( ( m_iSwing++ ) % 2 ) + 1 )
		{
		case 0:
			SendWeaponAnim( CROWBAR_ATTACK1HIT );
			break;
		case 1:
			SendWeaponAnim( CROWBAR_ATTACK2HIT );
			break;
		case 2:
			SendWeaponAnim( CROWBAR_ATTACK3HIT );
			break;
		}

		m_pPlayer->SetAnimation( PLAYER_ATTACK1 );

#if !CLIENT_DLL
		fDidHit = TRUE;
		CBaseEntity *pEntity = CBaseEntity::Instance( tr.pHit );

		float flVol = 1.0f;
		int fHitWorld = TRUE;

		if( pEntity )
		{
			if( pEntity->pev->movetype != MOVETYPE_NONE && pEntity->pev->movetype != MOVETYPE_PUSH )
			{
				Vector vecPush = gpGlobals->v_forward * 850.0f;
				vecPush.z += 250.0f;
				pEntity->pev->velocity = pEntity->pev->velocity + vecPush;
				pEntity->pev->flags &= ~FL_ONGROUND;
			}

			ClearMultiDamage();
			pEntity->TraceAttack( m_pPlayer->pev, gSkillData.plrDmgCrowbar, gpGlobals->v_forward, &tr, DMG_CLUB ); 
			ApplyMultiDamage( m_pPlayer->pev, m_pPlayer->pev );

			if( pEntity->Classify() != CLASS_NONE && pEntity->Classify() != CLASS_MACHINE )
			{
				switch( RANDOM_LONG( 0, 2 ) )
				{
				case 0:
					EMIT_SOUND( ENT( m_pPlayer->pev ), CHAN_ITEM, "weapons/cbar_hitbod1.wav", 1.0f, ATTN_NORM );
					break;
				case 1:
					EMIT_SOUND( ENT( m_pPlayer->pev ), CHAN_ITEM, "weapons/cbar_hitbod2.wav", 1.0f, ATTN_NORM );
					break;
				case 2:
					EMIT_SOUND( ENT( m_pPlayer->pev ), CHAN_ITEM, "weapons/cbar_hitbod3.wav", 1.0f, ATTN_NORM );
					break;
				}

				m_pPlayer->m_iWeaponVolume = CROWBAR_BODYHIT_VOLUME;

				if( !pEntity->IsAlive() )
				{
#if CROWBAR_FIX_RAPID_CROWBAR
					m_flNextPrimaryAttack = GetNextAttackDelay( 0.35f );
#endif
					return TRUE;
				}
				else
					flVol = 0.1f;

				fHitWorld = FALSE;
			}
		}

		if( fHitWorld )
		{
			float fvolbar = TEXTURETYPE_PlaySound( &tr, vecSrc, vecSrc + ( vecEnd - vecSrc ) * 2.0f, BULLET_PLAYER_CROWBAR );

			if( g_pGameRules->IsMultiplayer() )
			{
				fvolbar = 1.0f;
			}

			switch( RANDOM_LONG( 0, 1 ) )
			{
			case 0:
				EMIT_SOUND_DYN( ENT( m_pPlayer->pev ), CHAN_ITEM, "weapons/cbar_hit1.wav", fvolbar, ATTN_NORM, 0, 98 + RANDOM_LONG( 0, 3 ) ); 
				break;
			case 1:
				EMIT_SOUND_DYN( ENT( m_pPlayer->pev ), CHAN_ITEM, "weapons/cbar_hit2.wav", fvolbar, ATTN_NORM, 0, 98 + RANDOM_LONG( 0, 3 ) );
				break;
			}

			m_trHit = tr;
		}

		m_pPlayer->m_iWeaponVolume = (int)( flVol * CROWBAR_WALLHIT_VOLUME );

		SetThink( &CCrowbar::Smack );
		pev->nextthink = gpGlobals->time + 0.15f;
#endif
#if CROWBAR_DELAY_FIX
		m_flNextPrimaryAttack = UTIL_WeaponTimeBase() + 0.35f;
#else
		m_flNextPrimaryAttack = GetNextAttackDelay( 0.35f );
#endif
	}
#if CROWBAR_IDLE_ANIM
	m_flTimeWeaponIdle = UTIL_WeaponTimeBase() + UTIL_SharedRandomFloat( m_pPlayer->random_seed, 10, 15 );
#endif
	return fDidHit;
}

#if CROWBAR_IDLE_ANIM
void CCrowbar::WeaponIdle( void )
{
	if( m_flTimeWeaponIdle < UTIL_WeaponTimeBase() )
	{
		int iAnim;
		float flRand = UTIL_SharedRandomFloat( m_pPlayer->random_seed, 0, 1 );
		if( flRand > 0.9f )
		{
			iAnim = CROWBAR_IDLE2;
			m_flTimeWeaponIdle = UTIL_WeaponTimeBase() + 160.0f / 30.0f;
		}
		else
		{
			if( flRand > 0.5f )
			{
				iAnim = CROWBAR_IDLE;
				m_flTimeWeaponIdle = UTIL_WeaponTimeBase() + 70.0f / 25.0f;
			}
			else
			{
				iAnim = CROWBAR_IDLE3;
				m_flTimeWeaponIdle = UTIL_WeaponTimeBase() + 160.0f / 30.0f;
			}
		}
		SendWeaponAnim( iAnim );
	}
}
#endif
