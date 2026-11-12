// actor_navigation.cpp -- actor paths: path generation, the A* searches over the
// node network, and the lookahead the actors steer by
//
// A path is stored backwards: pts[0] is the goal, pts[wPathLen - 1] is where the
// actor started; vCurrPoint / fCurrLength are the part of the segment from
// pts[wPathLen - 1] to pts[wPathLen - 2] that is still left.

#include "g_local.h"

#define PATH_NEAREST_NODES          64
#define PATH_NEAREST_NODE_DIST      192.0f

/*
=================
Path_GetPathDir
=================
*/
float Path_GetPathDir( float *delta, const float *vFrom, const float *vTo ) {
	float fDistSqrd;
	float fDist;
	float fInvDist;

	delta[0] = vTo[0] - vFrom[0];
	delta[1] = vTo[1] - vFrom[1];
	fDistSqrd = delta[0] * delta[0] + delta[1] * delta[1];
	fDist = sqrt( fDistSqrd );
	fInvDist = 1.0f / fDist;
	delta[0] = fInvDist * delta[0];
	delta[1] = fInvDist * delta[1];
	return fDist;
}

/*
=================
Path_AddTrimmedAmount

Gives back the lookahead amount of the part of the path the actor has left
=================
*/
void Path_AddTrimmedAmount( path_t *pPath, const vec3_t vStartPos ) {
	int i;
	pathpoint_t *pt;
	float vDelta[2];
	float fDist;
	float fBestDist;
	float fAmount;
	float fBestAmount;
	float fArea;

	i = pPath->wPathLen - 1;
	if ( i <= pPath->wNegotiationStartNode ) {
		return;
	}

	fBestDist = ( VectorDistance2D( pPath->pts[i - 1].vOrigPoint, vStartPos ) );
	fAmount = 0;
	fBestAmount = 0;
	do {
		pt = &pPath->pts[i];
		vDelta[0] = pt->vOrigPoint[0] - vStartPos[0];
		vDelta[1] = pt->vOrigPoint[1] - vStartPos[1];
		fDist = ( (float)sqrt( vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] ) );
		if ( fDist <= fBestDist ) {
			fBestDist = fDist;
			fBestAmount = fAmount;
		}
		i++;
		if ( i >= pPath->wOrigPathLen ) {
			break;
		}
		fArea = PM_FloatAbs( vDelta[1] * pt->fDir2D[0] - vDelta[0] * pt->fDir2D[1] );
		fAmount += fArea * pt->fOrigLength;
	} while ( fAmount <= 32768.0f );

	pt = &pPath->pts[pPath->wPathLen - 2];
	vDelta[0] = pt->vOrigPoint[0] - vStartPos[0];
	vDelta[1] = pt->vOrigPoint[1] - vStartPos[1];
	fArea = PM_FloatAbs( vDelta[1] * pt->fDir2D[0] - vDelta[0] * pt->fDir2D[1] );
	fBestAmount += ( pt->fOrigLength - pPath->fCurrLength ) * fArea;
	pPath->fLookaheadAmount += fBestAmount;
}

/*
=================
Path_SubtractTrimmedAmount
=================
*/
static void Path_SubtractTrimmedAmount( path_t *pPath, const float *vStartPos ) {
	int i;
	pathpoint_t *pt;
	float vDelta[2];
	float fArea;
	float fAmount;

	if ( pPath->wPathLen == pPath->wOrigPathLen ) {
		return;
	}

	pt = &pPath->pts[pPath->wPathLen - 2];
	vDelta[0] = pt->vOrigPoint[0] - vStartPos[0];
	vDelta[1] = pt->vOrigPoint[1] - vStartPos[1];
	fArea = PM_FloatAbs( vDelta[1] * pt->fDir2D[0] - vDelta[0] * pt->fDir2D[1] );
	fAmount = ( ( pt->fOrigLength - pPath->fCurrLength ) * fArea );
	for ( i = pPath->wPathLen - 1; i < pPath->wOrigPathLen - 1; i++ ) {
		pt = &pPath->pts[i];
		vDelta[0] = pt->vOrigPoint[0] - vStartPos[0];
		vDelta[1] = pt->vOrigPoint[1] - vStartPos[1];
		fArea = PM_FloatAbs( vDelta[1] * pt->fDir2D[0] - vDelta[0] * pt->fDir2D[1] );
		fAmount += fArea * pt->fOrigLength;
	}

	pPath->fLookaheadAmount -= fAmount;
	if ( pPath->fLookaheadAmount < 64.0f ) {
		pPath->fLookaheadAmount = 64.0f;
	}
}

/*
=================
Path_SetLookaheadToStart
=================
*/
static void __stdcall Path_SetLookaheadToStart( path_t *pPath, const float *vStartPos, int bSubtractTrimmedAmount ) {
	float fDist;

	VectorSubtract( pPath->vCurrPoint, vStartPos, pPath->lookaheadDir );
	fDist = VectorNormalize2D( pPath->lookaheadDir );
	pPath->fLookaheadDist = fDist;
	pPath->lookaheadDir[2] = fDist != 0 ? pPath->lookaheadDir[2] / fDist : 0.0f;
	pPath->fLookaheadDistToNextNode = 0;
	pPath->lookaheadNextNode = pPath->wPathLen - 1;
	Path_UpdateLookahead( pPath, vStartPos, 0, bSubtractTrimmedAmount );
}

/*
=================
Path_TransferLookahead

Carries the lookahead amount of the old path over to a new one
=================
*/
static void Path_TransferLookahead( path_t *pPath, const float *vStartPos ) {
	int i;
	int bFirst;
	int bSameSide;
	float vDelta[2];
	float vOldDir[2];
	vec3_t vPoint;
	float fLookaheadAmount;
	float fTotal;
	float fBestTotal;
	float fBestDot;
	float fDot;
	float fLength;
	float fArea;
	float fCross;
	float fPrevCross;
	float fAmount;
	float fFrac;
	pathpoint_t *pt;

	if ( pPath->fLookaheadDist == 0 ) {
		Path_SetLookaheadToStart( pPath, vStartPos, 0 );
		return;
	}

	fTotal = 0;
	fLookaheadAmount = pPath->fLookaheadAmount;
	vOldDir[0] = pPath->lookaheadDir[0];
	vOldDir[1] = pPath->lookaheadDir[1];
	vDelta[0] = pPath->vCurrPoint[0] - vStartPos[0];
	vDelta[1] = pPath->vCurrPoint[1] - vStartPos[1];
	fLength = VectorNormalize2D( vDelta );
	fBestTotal = 0;
	bFirst = 1;
	i = pPath->wPathLen - 2;
	fPrevCross = ( vDelta[1] * vOldDir[0] - vDelta[0] * vOldDir[1] ) * fLength;
	fBestDot = vDelta[1] * vOldDir[1] + vDelta[0] * vOldDir[0];
	for ( ; i >= pPath->wNegotiationStartNode; i--, bFirst = 0 ) {
		pt = &pPath->pts[i];
		vDelta[0] = pt->vOrigPoint[0] - vStartPos[0];
		vDelta[1] = pt->vOrigPoint[1] - vStartPos[1];
		if ( !bFirst ) {
			fLength = pt->fOrigLength;
		} else {
			fLength = pPath->fCurrLength;
		}
		fArea = vDelta[1] * pt->fDir2D[0] - vDelta[0] * pt->fDir2D[1];
		bSameSide = fArea * ( vOldDir[1] * pt->fDir2D[0] - vOldDir[0] * pt->fDir2D[1] ) > 0;
		fArea = PM_FloatAbs( fArea );
		fCross = vDelta[1] * vOldDir[0] - vDelta[0] * vOldDir[1];
		if ( bSameSide && fCross * fPrevCross < 0 ) {
			// the old lookahead line crosses this segment
			fAmount = fArea * fPrevCross * fLength / ( fPrevCross - fCross ) + fTotal;
			if ( fAmount >= fLookaheadAmount ) {
				Path_UpdateLookahead( pPath, vStartPos, 0, 1 );
				return;
			}
			while ( i > pPath->wNegotiationStartNode ) {
				fTotal += fArea * fLength;
				if ( fTotal >= fLookaheadAmount ) {
					break;
				}
				i--;
				fPrevCross = fCross;
				vDelta[0] = pPath->pts[i].vOrigPoint[0] - vStartPos[0];
				vDelta[1] = pPath->pts[i].vOrigPoint[1] - vStartPos[1];
				fLength = pPath->pts[i].fOrigLength;
				fArea = vDelta[1] * pPath->pts[i].fDir2D[0] - vDelta[0] * pPath->pts[i].fDir2D[1];
				bSameSide = fArea * ( vOldDir[1] * pPath->pts[i].fDir2D[0] - vOldDir[0] * pPath->pts[i].fDir2D[1] ) > 0;
				fArea = PM_FloatAbs( fArea );
				fCross = vDelta[1] * vOldDir[0] - vDelta[0] * vOldDir[1];
				if ( bSameSide && fCross * fPrevCross < 0 ) {
					fAmount = fArea * fPrevCross * fLength / ( fPrevCross - fCross ) + fTotal;
					if ( fAmount >= fLookaheadAmount ) {
						Path_UpdateLookahead( pPath, vStartPos, 0, 1 );
						return;
					}
				}
			}
			if ( fAmount < 64.0f ) {
				fAmount = 64.0f;
			}
			pPath->fLookaheadAmount = fAmount;
			Path_UpdateLookahead( pPath, vStartPos, 0, 1 );
			return;
		}

		fTotal += fArea * fLength;
		if ( fTotal >= fLookaheadAmount ) {
			// the lookahead ends on this segment
			fFrac = ( fTotal - fLookaheadAmount ) / fArea;
			vPoint[0] = pt->vOrigPoint[0] - fFrac * pt->fDir2D[0];
			vPoint[1] = pt->vOrigPoint[1] - fFrac * pt->fDir2D[1];
			vDelta[0] = vPoint[0] - vStartPos[0];
			vDelta[1] = vPoint[1] - vStartPos[1];
			VectorNormalize2D( vDelta );
			if ( vDelta[1] * vOldDir[1] + vDelta[0] * vOldDir[0] < fBestDot ) {
				Path_SetLookaheadToStart( pPath, vStartPos, 1 );
				if ( !( pPath->flags & PF_LOOKAHEAD_GROWING ) && pPath->fLookaheadAmount > fBestTotal ) {
					if ( fBestTotal < 64.0f ) {
						fBestTotal = 64.0f;
					}
					pPath->fLookaheadAmount = fBestTotal;
				}
			} else {
				Path_SetLookaheadToStart( pPath, vStartPos, 0 );
			}
			return;
		}
		fPrevCross = fCross;
		VectorNormalize2D( vDelta );
		fDot = vDelta[1] * vOldDir[1] + vDelta[0] * vOldDir[0];
		if ( fDot >= fBestDot ) {
			fBestDot = fDot;
			fBestTotal = fTotal;
		}
	}

	if ( fBestTotal != fTotal ) {
		Path_SetLookaheadToStart( pPath, vStartPos, 1 );
		if ( !( pPath->flags & PF_LOOKAHEAD_GROWING ) && pPath->fLookaheadAmount > fBestTotal ) {
			if ( fBestTotal < 64.0f ) {
				fBestTotal = 64.0f;
			}
			pPath->fLookaheadAmount = fBestTotal;
		}
	} else {
		Path_SetLookaheadToStart( pPath, vStartPos, 0 );
	}
}

/*
=================
Path_GeneratePath

Builds the path from the parent links the search left, from pNodeTo back to pNodeFrom
=================
*/
static int __stdcall Path_GeneratePath( path_t *pPath, team_t eTeam, const float *vStartPos, const float *vGoalPos,
							  pathnode_t *pNodeTo, pathnode_t *pNodeFrom, int bIncludeGoalPos,
							  int bAllowNegotiationLinks ) {
	pathpoint_t *pts;
	pathpoint_t *pt;
	pathnode_t *pNode;
	pathnode_t *pNegotiationNode;
	pathnode_t *pNegotiationEnd;
	int iPathLen;
	int i;
	int j;
	int iEndNodeNum;
	int iSkip;
	int flags;
	int bKeepLookahead;
	int bTruncated;
	float fDist;
	pathpoint_t pathPoints[PATH_MAX_NODES + 2];

	Path_AddTrimmedAmount( pPath, vStartPos );

	pts = pPath->pts;
	if ( bIncludeGoalPos ) {
		VectorCopy( vGoalPos, pts[0].vOrigPoint );
		pts[0].iNodeNum = -1;
		if ( vGoalPos[0] == pNodeTo->vOrigin[0] && vGoalPos[1] == pNodeTo->vOrigin[1] ) {
			pts[0].iNodeNum = pNodeTo - g_path.nodes;
			if ( pNodeTo != pNodeFrom ) {
				pNode = pNodeTo->pParent;
			} else {
				pNode = NULL;
			}
		} else {
			pNode = pNodeTo;
		}
	} else {
		VectorCopy( pNodeTo->vOrigin, pts[0].vOrigPoint );
		pts[0].iNodeNum = pNodeTo - g_path.nodes;
		if ( pNodeTo != pNodeFrom ) {
			pNode = pNodeTo->pParent;
		} else {
			pNode = NULL;
		}
	}

	iPathLen = 1;
	if ( pNode ) {
		VectorCopy( pNode->vOrigin, pts[1].vOrigPoint );
		pts[1].iNodeNum = pNode - g_path.nodes;
		for ( iPathLen = 2; pNode != pNodeFrom; iPathLen++ ) {
			pNode = pNode->pParent;
			if ( iPathLen == PATH_MAX_POINTS ) {
				memcpy( pathPoints, pts, PATH_MAX_POINTS * sizeof( pathpoint_t ) );
				pts = pathPoints;
			}
			VectorCopy( pNode->vOrigin, pts[iPathLen].vOrigPoint );
			pts[iPathLen].iNodeNum = pNode - g_path.nodes;
		}
	}

	flags = pPath->flags;
	bKeepLookahead = flags & PF_KEEP_LOOKAHEAD;
	pPath->flags = 0;
	if ( !pPath->wPathLen || pts[0].vOrigPoint[0] != pPath->vFinalGoal[0] || pts[0].vOrigPoint[1] != pPath->vFinalGoal[1]
		 || pts[0].vOrigPoint[2] != pPath->vFinalGoal[2] ) {
		pPath->iPathEndTime = 0;
	}
	pPath->wPathLen = 0;
	pPath->wOrigPathLen = 0;
	pPath->wDodgeCount = 0;
	VectorCopy( pts[0].vOrigPoint, pPath->vFinalGoal );

	for ( i = iPathLen - 1; i > 0; i-- ) {
		pt = &pts[i];
		if ( pt->iNodeNum < 0 || pts[i - 1].iNodeNum < 0 ) {
			continue;
		}
		pNegotiationNode = &g_path.nodes[pt->iNodeNum];
		if ( pNegotiationNode->type != NODE_NEGOTIATION_BEGIN ) {
			continue;
		}
		iEndNodeNum = pts[i - 1].iNodeNum;
		pNegotiationEnd = &g_path.nodes[iEndNodeNum];
		if ( pNegotiationEnd->type != NODE_NEGOTIATION_END ) {
			continue;
		}
		if ( pNegotiationNode->target != pNegotiationEnd->targetname ) {
			continue;
		}
		if ( !bAllowNegotiationLinks ) {
			return 0;
		}
		break;
	}

	bTruncated = pts != pPath->pts;
	if ( bTruncated ) {
		if ( iPathLen > PATH_MAX_POINTS ) {
			iSkip = iPathLen - PATH_MAX_POINTS;
		} else {
			iSkip = 0;
		}
		iPathLen -= iSkip;
		memcpy( pPath->pts, &pts[iSkip], iPathLen * sizeof( pathpoint_t ) );
		pPath->flags |= PF_TRUNCATED;
		i -= iSkip;
		if ( i < 0 ) {
			i = 0;
		}
		pts = pPath->pts;
	}
	pPath->wNegotiationStartNode = i;

	pts[iPathLen - 1].fOrigLength = 0;
	pts[iPathLen - 1].fDir2D[0] = 0;
	pts[iPathLen - 1].fDir2D[1] = 0;
	VectorCopy( pts[iPathLen - 1].vOrigPoint, pPath->vCurrPoint );
	for ( j = 0; j < iPathLen - 1; j++ ) {
		fDist = Path_GetPathDir( pts[j].fDir2D, pts[j + 1].vOrigPoint, pts[j].vOrigPoint );
		pts[j].fOrigLength = fDist;
	}

	pPath->fCurrLength = iPathLen > 1 ? pts[iPathLen - 2].fOrigLength : 0;
	pPath->wPathLen = iPathLen;
	pPath->wOrigPathLen = iPathLen;
	if ( bAllowNegotiationLinks ) {
		pPath->flags |= PF_ALLOW_NEGOTIATION;
	}
	pPath->eTeam = eTeam;
	pPath->iPathTime = level.time;
	Path_TransferLookahead( pPath, vStartPos );
	if ( bKeepLookahead ) {
		pPath->fLookaheadAmount = 32768.0f;
	}
	return 1;
}

/*
==============================================================================

A* SEARCH

The open list is sorted by cost + heuristic; its head is a dummy node on the
stack. The search info class decides which nodes are skipped, the heuristic and
when the search is done.

==============================================================================
*/

/*
=================
Path_AStarAlgorithm
=================
*/
template <class T>
int Path_AStarAlgorithm( path_t *pPath, team_t eTeam, const float *vStartPos, pathnode_t *pNodeFrom,
						 const float *vGoalPos, int bIncludeGoalPos, int bAllowNegotiationLinks,
						 T &customSearchInfo ) {
	pathnode_t *pCurrNode;
	pathnode_t *pSuccessor;
	pathnode_t *pInsert;
	pathnode_t *pNext;
	int i;
	float fCost;
	float fTotalCost;
	pathnode_t topParent;

	level.iSearchFrame++;
	pNodeFrom->iSearchFrame = level.iSearchFrame;
	pNodeFrom->pParent = &topParent;
	pNodeFrom->pNextOpen = NULL;
	pNodeFrom->pPrevOpen = &topParent;
	pNodeFrom->fCost = 0;
	topParent.pNextOpen = pNodeFrom;

	while ( topParent.pNextOpen ) {
		pCurrNode = topParent.pNextOpen;
		if ( customSearchInfo.PathComplete( pCurrNode, vGoalPos ) ) {
			if ( !pPath ) {
				return 1;
			}
			return Path_GeneratePath( pPath, eTeam, vStartPos, vGoalPos, pCurrNode, pNodeFrom, bIncludeGoalPos,
									  bAllowNegotiationLinks );
		}

		topParent.pNextOpen = pCurrNode->pNextOpen;
		if ( topParent.pNextOpen ) {
			topParent.pNextOpen->pPrevOpen = &topParent;
		}

		for ( i = 0; i < pCurrNode->wLinkCount; i++ ) {
			if ( pCurrNode->Links[i].ubBadPlaceCount[eTeam] ) {
				continue;
			}
			pSuccessor = &g_path.nodes[pCurrNode->Links[i].nodeNum];
			if ( customSearchInfo.IgnoreNode( pSuccessor ) ) {
				continue;
			}
			fCost = pCurrNode->Links[i].fDist + pCurrNode->fCost;
			if ( pSuccessor->iSearchFrame == level.iSearchFrame ) {
				if ( pSuccessor->fCost <= fCost ) {
					continue;
				}
				if ( pSuccessor->pPrevOpen ) {
					pSuccessor->pPrevOpen->pNextOpen = pSuccessor->pNextOpen;
					if ( pSuccessor->pNextOpen ) {
						pSuccessor->pNextOpen->pPrevOpen = pSuccessor->pPrevOpen;
					}
				}
			} else {
				pSuccessor->iSearchFrame = level.iSearchFrame;
				pSuccessor->fHeuristic = customSearchInfo.EvaluateHeuristic( pSuccessor, vGoalPos );
			}
			pSuccessor->pParent = pCurrNode;
			pSuccessor->fCost = fCost;
			fTotalCost = fCost + pSuccessor->fHeuristic;

			pInsert = &topParent;
			while ( pInsert->pNextOpen ) {
				pNext = pInsert->pNextOpen;
				if ( pNext->fHeuristic + pNext->fCost >= fTotalCost ) {
					break;
				}
				pInsert = pNext;
			}
			pSuccessor->pPrevOpen = pInsert;
			pSuccessor->pNextOpen = pInsert->pNextOpen;
			pInsert->pNextOpen = pSuccessor;
			if ( pSuccessor->pNextOpen ) {
				pSuccessor->pNextOpen->pPrevOpen = pSuccessor;
			}
		}

		pCurrNode->pPrevOpen = NULL;
	}

	return 0;
}

// a path to a node
class CustomSearchInfo_FindPath {
public:
	pathnode_t *m_pNodeTo;

	bool PathComplete( pathnode_t *pNode, const float *vGoalPos ) {
		if ( pNode == m_pNodeTo ) {
			return true;
		}
		return false;
	}
	float EvaluateHeuristic( pathnode_t *pNode, const float *vGoalPos ) {
		float dx = pNode->vOrigin[0] - vGoalPos[0];
		float dy = pNode->vOrigin[1] - vGoalPos[1];
		return sqrt( dx * dx + dy * dy );
	}
	bool IgnoreNode( pathnode_t *pNode ) {
		return false;
	}
};

/*
=================
Path_FindPathFromTo
=================
*/
int __stdcall Path_FindPathFromTo( path_t *pPath, team_t eTeam, pathnode_t *pNodeFrom, const float *vStartPos,
						 pathnode_t *pNodeTo, const float *vGoalPos, int bAllowNegotiationLinks ) {
	CustomSearchInfo_FindPath info;

	info.m_pNodeTo = pNodeTo;
	return Path_AStarAlgorithm( pPath, eTeam, vStartPos, pNodeFrom, vGoalPos, 1, bAllowNegotiationLinks, info );
}

/*
=================
Path_FindPath
=================
*/
int __stdcall Path_FindPath( path_t *pPath, team_t eTeam, const float *vStartPos, const float *vGoalPos,
				   int bAllowNegotiationLinks ) {
	pathnode_t *pNodeTo;
	pathnode_t *pNodeFrom;
	int returnCount;
	pathsort_t nodes[PATH_NEAREST_NODES];

	pNodeTo = Path_NearestNode( vGoalPos, nodes, PATH_NEAREST_NODES, -2, PATH_NEAREST_NODE_DIST, &returnCount );
	if ( !pNodeTo ) {
		return 0;
	}
	pNodeFrom = Path_NearestNode( vStartPos, nodes, PATH_NEAREST_NODES, -2, PATH_NEAREST_NODE_DIST, &returnCount );
	if ( !pNodeFrom ) {
		return 0;
	}
	return Path_FindPathFromTo( pPath, eTeam, pNodeFrom, vStartPos, pNodeTo, vGoalPos, bAllowNegotiationLinks );
}

/*
=================
Path_FindPathFrom
=================
*/
int __stdcall Path_FindPathFrom( path_t *pPath, team_t eTeam, pathnode_t *pNodeFrom, const float *vStartPos,
					   const float *vGoalPos, int bAllowNegotiationLinks ) {
	pathnode_t *pNodeTo;
	int returnCount;
	pathsort_t nodes[PATH_NEAREST_NODES];

	pNodeTo = Path_NearestNode( vGoalPos, nodes, PATH_NEAREST_NODES, -2, PATH_NEAREST_NODE_DIST, &returnCount );
	if ( !pNodeTo ) {
		return 0;
	}
	return Path_FindPathFromTo( pPath, eTeam, pNodeFrom, vStartPos, pNodeTo, vGoalPos, bAllowNegotiationLinks );
}

// a path to a node that stays on the inner side of the planes
class CustomSearchInfo_FindPathNotCrossPlanes : public CustomSearchInfo_FindPath {
public:
	int m_iPlaneCount;
	const float ( *m_vNormal )[2];
	const float *m_fDist;

	bool IgnoreNode( pathnode_t *pNode ) {
		int i;

		for ( i = 0; i < m_iPlaneCount; i++ ) {
			if ( m_vNormal[i][1] * pNode->vOrigin[1] + m_vNormal[i][0] * pNode->vOrigin[0] > m_fDist[i] ) {
				return true;
			}
		}
		return false;
	}
};

/*
=================
Path_FindPathFromToNotCrossPlanes
=================
*/
int __stdcall Path_FindPathFromToNotCrossPlanes( path_t *pPath, team_t eTeam, pathnode_t *pNodeFrom,
									   const float *vStartPos, pathnode_t *pNodeTo, const float *vGoalPos,
									   const float ( *vNormal )[2], const float *fDist, int iPlaneCount,
									   int bAllowNegotiationLinks ) {
	CustomSearchInfo_FindPathNotCrossPlanes info;

	info.m_pNodeTo = pNodeTo;
	info.m_iPlaneCount = iPlaneCount;
	info.m_vNormal = vNormal;
	info.m_fDist = fDist;
	if ( info.IgnoreNode( pNodeFrom ) || info.IgnoreNode( pNodeTo ) ) {
		return 0;
	}
	return Path_AStarAlgorithm( pPath, eTeam, vStartPos, pNodeFrom, vGoalPos, 1, bAllowNegotiationLinks, info );
}

/*
=================
Path_FindPathNotCrossPlanes
=================
*/
int __stdcall Path_FindPathNotCrossPlanes( path_t *pPath, team_t eTeam, const float *vStartPos, const float *vGoalPos,
								 const float ( *vNormal )[2], const float *fDist, int iPlaneCount,
								 int bAllowNegotiationLinks ) {
	pathnode_t *pNodeTo;
	pathnode_t *pNodeFrom;
	int returnCount;
	pathsort_t nodes[PATH_NEAREST_NODES];

	pNodeTo = Path_NearestNodeNotCrossPlanes( vGoalPos, nodes, PATH_NEAREST_NODES, -2, PATH_NEAREST_NODE_DIST,
											  vNormal, fDist, iPlaneCount, &returnCount );
	if ( !pNodeTo ) {
		return 0;
	}
	pNodeFrom = Path_NearestNodeNotCrossPlanes( vStartPos, nodes, PATH_NEAREST_NODES, -2, PATH_NEAREST_NODE_DIST,
												vNormal, fDist, iPlaneCount, &returnCount );
	if ( !pNodeFrom ) {
		return 0;
	}
	return Path_FindPathFromToNotCrossPlanes( pPath, eTeam, pNodeFrom, vStartPos, pNodeTo, vGoalPos, vNormal,
											  fDist, iPlaneCount, bAllowNegotiationLinks );
}

/*
=================
Path_FindPathFromNotCrossPlanes
=================
*/
int __stdcall Path_FindPathFromNotCrossPlanes( path_t *pPath, team_t eTeam, pathnode_t *pNodeFrom, const float *vStartPos,
									 const float *vGoalPos, const float ( *vNormal )[2], const float *fDist,
									 int iPlaneCount, int bAllowNegotiationLinks ) {
	pathnode_t *pNodeTo;
	int returnCount;
	pathsort_t nodes[PATH_NEAREST_NODES];

	pNodeTo = Path_NearestNodeNotCrossPlanes( vGoalPos, nodes, PATH_NEAREST_NODES, -2, PATH_NEAREST_NODE_DIST,
											  vNormal, fDist, iPlaneCount, &returnCount );
	if ( !pNodeTo ) {
		return 0;
	}
	return Path_FindPathFromToNotCrossPlanes( pPath, eTeam, pNodeFrom, vStartPos, pNodeTo, vGoalPos, vNormal,
											  fDist, iPlaneCount, bAllowNegotiationLinks );
}

// a path to anywhere at least m_fDistAway from a point; the farthest node
// reached if there is none
class CustomSearchInfo_FindPathAway {
public:
	float m_vAwayFromPos[2];
	float m_fDistAway;
	float m_fDistAwaySqrd;
	float m_fInitialDistSqrd;
	float m_fBestDistSqrd;
	pathnode_t *m_pBestNode;

	CustomSearchInfo_FindPathAway() {
		m_fBestDistSqrd = -1.0f;
		m_pBestNode = NULL;
	}
	bool PathComplete( pathnode_t *pNode, const float *vGoalPos ) {
		float fDistSqrd;

		fDistSqrd = VectorDistanceSquared2D( m_vAwayFromPos, pNode->vOrigin );
		if ( fDistSqrd >= m_fDistAwaySqrd ) {
			return true;
		}
		if ( fDistSqrd > m_fBestDistSqrd ) {
			m_fBestDistSqrd = fDistSqrd;
			m_pBestNode = pNode;
		}
		return false;
	}
	float EvaluateHeuristic( pathnode_t *pNode, const float *vGoalPos ) {
		return m_fDistAway - VectorDistance2D( m_vAwayFromPos, pNode->vOrigin );
	}
	bool IgnoreNode( pathnode_t *pNode ) {
		return false;
	}
};

/*
=================
Path_FindPathFromAway
=================
*/
int __stdcall Path_FindPathFromAway( path_t *pPath, team_t eTeam, pathnode_t *pNodeFrom, const float *vStartPos,
						   const float *vAwayFromPos, float fDistAway, int bAllowNegotiationLinks ) {
	CustomSearchInfo_FindPathAway info;

	info.m_vAwayFromPos[0] = vAwayFromPos[0];
	info.m_vAwayFromPos[1] = vAwayFromPos[1];
	info.m_fDistAway = fDistAway;
	info.m_fDistAwaySqrd = fDistAway * fDistAway;
	info.m_fInitialDistSqrd = VectorDistanceSquared2D( vStartPos, vAwayFromPos );
	if ( Path_AStarAlgorithm( pPath, eTeam, vStartPos, pNodeFrom, NULL, 0, bAllowNegotiationLinks, info ) ) {
		return 1;
	}
	if ( info.m_pBestNode == pNodeFrom ) {
		return 0;
	}
	if ( !pPath ) {
		return 1;
	}
	return Path_GeneratePath( pPath, eTeam, vStartPos, NULL, info.m_pBestNode, pNodeFrom, 0, bAllowNegotiationLinks );
}

/*
=================
Path_FindPathAway
=================
*/
int __stdcall Path_FindPathAway( path_t *pPath, team_t eTeam, const float *vStartPos, const float *vAwayFromPos,
					   float fDistAway, int bAllowNegotiationLinks ) {
	pathnode_t *pNodeFrom;
	int returnCount;
	pathsort_t nodes[PATH_NEAREST_NODES];

	pNodeFrom = Path_NearestNode( vStartPos, nodes, PATH_NEAREST_NODES, -2, PATH_NEAREST_NODE_DIST, &returnCount );
	if ( !pNodeFrom ) {
		return 0;
	}
	return Path_FindPathFromAway( pPath, eTeam, pNodeFrom, vStartPos, vAwayFromPos, fDistAway,
								  bAllowNegotiationLinks );
}

// a path away that stays on the inner side of the planes
class CustomSearchInfo_FindPathAwayNotCrossPlanes : public CustomSearchInfo_FindPathAway {
public:
	int m_iPlaneCount;
	const float ( *m_vNormal )[2];
	const float *m_fDist;

	bool IgnoreNode( pathnode_t *pNode ) {
		int i;

		for ( i = 0; i < m_iPlaneCount; i++ ) {
			if ( m_vNormal[i][1] * pNode->vOrigin[1] + m_vNormal[i][0] * pNode->vOrigin[0] > m_fDist[i] ) {
				return true;
			}
		}
		return false;
	}
};

/*
=================
Path_FindPathFromAwayNotCrossPlanes
=================
*/
int __stdcall Path_FindPathFromAwayNotCrossPlanes( path_t *pPath, team_t eTeam, pathnode_t *pNodeFrom,
										 const float *vStartPos, const float *vAwayFromPos, float fDistAway,
										 const float ( *vNormal )[2], const float *fDist, int iPlaneCount,
										 int bAllowNegotiationLinks ) {
	CustomSearchInfo_FindPathAwayNotCrossPlanes info;

	info.m_vAwayFromPos[0] = vAwayFromPos[0];
	info.m_vAwayFromPos[1] = vAwayFromPos[1];
	info.m_fDistAway = fDistAway;
	info.m_fDistAwaySqrd = fDistAway * fDistAway;
	info.m_iPlaneCount = iPlaneCount;
	info.m_vNormal = vNormal;
	info.m_fDist = fDist;
	if ( info.IgnoreNode( pNodeFrom ) ) {
		return 0;
	}
	return Path_AStarAlgorithm( pPath, eTeam, vStartPos, pNodeFrom, NULL, 0, bAllowNegotiationLinks, info );
}

/*
=================
Path_FindPathAwayNotCrossPlanes
=================
*/
int __stdcall Path_FindPathAwayNotCrossPlanes( path_t *pPath, team_t eTeam, const float *vStartPos,
									 const float *vAwayFromPos, float fDistAway, const float ( *vNormal )[2],
									 const float *fDist, int iPlaneCount, int bAllowNegotiationLinks ) {
	pathnode_t *pNodeFrom;
	int returnCount;
	pathsort_t nodes[PATH_NEAREST_NODES];

	pNodeFrom = Path_NearestNodeNotCrossPlanes( vStartPos, nodes, PATH_NEAREST_NODES, -2, PATH_NEAREST_NODE_DIST,
												vNormal, fDist, iPlaneCount, &returnCount );
	if ( !pNodeFrom ) {
		return 0;
	}
	return Path_FindPathFromAwayNotCrossPlanes( pPath, eTeam, pNodeFrom, vStartPos, vAwayFromPos, fDistAway,
												vNormal, fDist, iPlaneCount, bAllowNegotiationLinks );
}

// a path to anywhere within the goal radius
class CustomSearchInfo_FindPathNear {
public:
	float m_fGoalRadiusSqrd;

	bool PathComplete( pathnode_t *pNode, const float *vGoalPos ) {
		if ( VectorDistanceSquared( pNode->vOrigin, vGoalPos ) < m_fGoalRadiusSqrd ) {
			return true;
		}
		return false;
	}
	float EvaluateHeuristic( pathnode_t *pNode, const float *vGoalPos ) {
		float vDelta[2];

		vDelta[0] = pNode->vOrigin[0] - vGoalPos[0];
		vDelta[1] = pNode->vOrigin[1] - vGoalPos[1];
		return sqrt( vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] );
	}
	bool IgnoreNode( pathnode_t *pNode ) {
		return false;
	}
};

/*
=================
Path_FindPathNear
=================
*/
int __stdcall Path_FindPathNear( path_t *pPath, team_t eTeam, const float *vStartPos, const float *vGoalPos,
					   float fGoalRadiusSqrd, int bAllowNegotiationLinks ) {
	pathnode_t *pNodeFrom;
	int returnCount;
	CustomSearchInfo_FindPathNear info;
	pathsort_t nodes[PATH_NEAREST_NODES];

	pNodeFrom = Path_NearestNode( vStartPos, nodes, PATH_NEAREST_NODES, -2, PATH_NEAREST_NODE_DIST, &returnCount );
	if ( !pNodeFrom ) {
		return 0;
	}
	info.m_fGoalRadiusSqrd = fGoalRadiusSqrd;
	return Path_AStarAlgorithm( pPath, eTeam, vStartPos, pNodeFrom, vGoalPos, 0, bAllowNegotiationLinks, info );
}

// a path near the goal that stays on the inner side of the planes
class CustomSearchInfo_FindPathNearNotCrossPlanes : public CustomSearchInfo_FindPathNear {
public:
	int m_iPlaneCount;
	const float ( *m_vNormal )[2];
	const float *m_fDist;

	bool IgnoreNode( pathnode_t *pNode ) {
		int i;

		for ( i = 0; i < m_iPlaneCount; i++ ) {
			if ( m_vNormal[i][1] * pNode->vOrigin[1] + m_vNormal[i][0] * pNode->vOrigin[0] > m_fDist[i] ) {
				return true;
			}
		}
		return false;
	}
};

/*
=================
Path_FindPathNearNotCrossPlanes
=================
*/
int __stdcall Path_FindPathNearNotCrossPlanes( path_t *pPath, team_t eTeam, const float *vStartPos, const float *vGoalPos,
									 float fGoalRadiusSqrd, const float ( *vNormal )[2], const float *fDist,
									 int iPlaneCount, int bAllowNegotiationLinks ) {
	pathnode_t *pNodeFrom;
	int returnCount;
	CustomSearchInfo_FindPathNearNotCrossPlanes info;
	pathsort_t nodes[PATH_NEAREST_NODES];

	pNodeFrom = Path_NearestNodeNotCrossPlanes( vStartPos, nodes, PATH_NEAREST_NODES, -2, PATH_NEAREST_NODE_DIST,
												vNormal, fDist, iPlaneCount, &returnCount );
	if ( !pNodeFrom ) {
		return 0;
	}
	info.m_fGoalRadiusSqrd = fGoalRadiusSqrd;
	info.m_iPlaneCount = iPlaneCount;
	info.m_vNormal = vNormal;
	info.m_fDist = fDist;
	return Path_AStarAlgorithm( pPath, eTeam, vStartPos, pNodeFrom, vGoalPos, 0, bAllowNegotiationLinks, info );
}

// a path near the goal through the nodes inside a cylinder
class CustomSearchInfo_FindPathInCylinderNear : public CustomSearchInfo_FindPathNear {
public:
	float m_vCylinderPos[2];
	float m_fCylinderRadiusSqrd;
	float m_fCylinderHalfHeightSqrd;

	bool IgnoreNode( pathnode_t *pNode ) {
		vec3_t vDelta;

		vDelta[2] = pNode->vOrigin[2] - m_vCylinderPos[2];
		if ( vDelta[2] * vDelta[2] > m_fCylinderHalfHeightSqrd ) {
			return true;
		}
		vDelta[0] = pNode->vOrigin[0] - m_vCylinderPos[0];
		vDelta[1] = pNode->vOrigin[1] - m_vCylinderPos[1];
		if ( vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] > m_fCylinderRadiusSqrd ) {
			return true;
		}
		return false;
	}
};

/*
=================
Path_FindPathInCylinderNear
=================
*/
int __stdcall Path_FindPathInCylinderNear( path_t *pPath, team_t eTeam, const float *vStartPos, const float *vGoalPos,
								 const float *vCylinderPos, float fCylinderRadiusSqrd,
								 float fCylinderHalfHeightSqrd, float fGoalRadiusSqrd,
								 int bAllowNegotiationLinks ) {
	pathnode_t *pNodeFrom;
	int returnCount;
	CustomSearchInfo_FindPathInCylinderNear info;
	pathsort_t nodes[PATH_NEAREST_NODES];

	pNodeFrom = Path_NearestNode( vStartPos, nodes, PATH_NEAREST_NODES, -2, PATH_NEAREST_NODE_DIST, &returnCount );
	if ( !pNodeFrom ) {
		return 0;
	}
	info.m_fGoalRadiusSqrd = fGoalRadiusSqrd;
	info.m_vCylinderPos[0] = vCylinderPos[0];
	info.m_vCylinderPos[1] = vCylinderPos[1];
	info.m_fCylinderRadiusSqrd = fCylinderRadiusSqrd;
	info.m_fCylinderHalfHeightSqrd = fCylinderHalfHeightSqrd;
	return Path_AStarAlgorithm( pPath, eTeam, vStartPos, pNodeFrom, vGoalPos, 0, bAllowNegotiationLinks, info );
}

// a path near the goal through the nodes inside a cylinder, on the inner side of the planes
class CustomSearchInfo_FindPathInCylinderNearNotCrossPlanes : public CustomSearchInfo_FindPathInCylinderNear {
public:
	int m_iPlaneCount;
	const float ( *m_vNormal )[2];
	const float *m_fDist;

	bool IgnoreNode( pathnode_t *pNode ) {
		int i;

		if ( CustomSearchInfo_FindPathInCylinderNear::IgnoreNode( pNode ) ) {
			return true;
		}
		for ( i = 0; i < m_iPlaneCount; i++ ) {
			if ( m_vNormal[i][1] * pNode->vOrigin[1] + m_vNormal[i][0] * pNode->vOrigin[0] > m_fDist[i] ) {
				return true;
			}
		}
		return false;
	}
};

/*
=================
Path_FindPathInCylinderNearNotCrossPlanes
=================
*/
int __stdcall Path_FindPathInCylinderNearNotCrossPlanes( path_t *pPath, team_t eTeam, const float *vStartPos,
											   const float *vGoalPos, const float *vCylinderPos,
											   float fCylinderRadiusSqrd, float fCylinderHalfHeightSqrd,
											   float fGoalRadiusSqrd, const float ( *vNormal )[2],
											   const float *fDist, int iPlaneCount, int bAllowNegotiationLinks ) {
	pathnode_t *pNodeFrom;
	int returnCount;
	CustomSearchInfo_FindPathInCylinderNearNotCrossPlanes info;
	pathsort_t nodes[PATH_NEAREST_NODES];

	pNodeFrom = Path_NearestNodeNotCrossPlanes( vStartPos, nodes, PATH_NEAREST_NODES, -2, PATH_NEAREST_NODE_DIST,
												vNormal, fDist, iPlaneCount, &returnCount );
	if ( !pNodeFrom ) {
		return 0;
	}
	info.m_fGoalRadiusSqrd = fGoalRadiusSqrd;
	info.m_vCylinderPos[0] = vCylinderPos[0];
	info.m_vCylinderPos[1] = vCylinderPos[1];
	info.m_fCylinderRadiusSqrd = fCylinderRadiusSqrd;
	info.m_fCylinderHalfHeightSqrd = fCylinderHalfHeightSqrd;
	info.m_iPlaneCount = iPlaneCount;
	info.m_vNormal = vNormal;
	info.m_fDist = fDist;
	return Path_AStarAlgorithm( pPath, eTeam, vStartPos, pNodeFrom, vGoalPos, 0, bAllowNegotiationLinks, info );
}

// a path to a node through the nodes inside a cylinder
class CustomSearchInfo_FindPathInCylinder : public CustomSearchInfo_FindPath {
public:
	float m_vCylinderPos[2];
	float m_fCylinderRadiusSqrd;
	float m_fCylinderHalfHeightSqrd;

	bool IgnoreNode( pathnode_t *pNode ) {
		vec3_t vDelta;
		float fDistSqrd;

		vDelta[2] = pNode->vOrigin[2] - m_vCylinderPos[2];
		if ( vDelta[2] * vDelta[2] > m_fCylinderHalfHeightSqrd ) {
			return true;
		}
		vDelta[0] = pNode->vOrigin[0] - m_vCylinderPos[0];
		vDelta[1] = pNode->vOrigin[1] - m_vCylinderPos[1];
		fDistSqrd = vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0];
		if ( fDistSqrd > m_fCylinderRadiusSqrd ) {
			return true;
		}
		return false;
	}
};

/*
=================
Path_FindPathFromInCylinder
=================
*/
int __stdcall Path_FindPathFromInCylinder( path_t *pPath, team_t eTeam, pathnode_t *pNodeFrom, const float *vStartPos,
								 const float *vGoalPos, const float *vCylinderPos, float fCylinderRadiusSqrd,
								 float fCylinderHalfHeightSqrd, int bAllowNegotiationLinks ) {
	pathnode_t *pNodeTo;
	int returnCount;
	CustomSearchInfo_FindPathInCylinder info;
	pathsort_t nodes[PATH_NEAREST_NODES];

	pNodeTo = Path_NearestNode( vGoalPos, nodes, PATH_NEAREST_NODES, -2, PATH_NEAREST_NODE_DIST, &returnCount );
	if ( !pNodeTo ) {
		return 0;
	}
	info.m_pNodeTo = pNodeTo;
	info.m_vCylinderPos[0] = vCylinderPos[0];
	info.m_vCylinderPos[1] = vCylinderPos[1];
	info.m_fCylinderRadiusSqrd = fCylinderRadiusSqrd;
	info.m_fCylinderHalfHeightSqrd = fCylinderHalfHeightSqrd;
	return Path_AStarAlgorithm( pPath, eTeam, vStartPos, pNodeFrom, vGoalPos, 1, bAllowNegotiationLinks, info );
}

// a path to a node through the nodes inside a cylinder, on the inner side of the planes
class CustomSearchInfo_FindPathInCylinderNotCrossPlanes : public CustomSearchInfo_FindPathInCylinder {
public:
	int m_iPlaneCount;
	const float ( *m_vNormal )[2];
	const float *m_fDist;

	bool IgnoreNode( pathnode_t *pNode ) {
		int i;

		if ( CustomSearchInfo_FindPathInCylinder::IgnoreNode( pNode ) ) {
			return true;
		}
		for ( i = 0; i < m_iPlaneCount; i++ ) {
			if ( m_vNormal[i][1] * pNode->vOrigin[1] + m_vNormal[i][0] * pNode->vOrigin[0] > m_fDist[i] ) {
				return true;
			}
		}
		return false;
	}
};

/*
=================
Path_FindPathFromInCylinderNotCrossPlanes
=================
*/
int __stdcall Path_FindPathFromInCylinderNotCrossPlanes( path_t *pPath, team_t eTeam, pathnode_t *pNodeFrom,
											   const float *vStartPos, const float *vGoalPos,
											   const float *vCylinderPos, float fCylinderRadiusSqrd,
											   float fCylinderHalfHeightSqrd, const float ( *vNormal )[2],
											   const float *fDist, int iPlaneCount, int bAllowNegotiationLinks ) {
	pathnode_t *pNodeTo;
	int returnCount;
	CustomSearchInfo_FindPathInCylinderNotCrossPlanes info;
	pathsort_t nodes[PATH_NEAREST_NODES];

	pNodeTo = Path_NearestNodeNotCrossPlanes( vGoalPos, nodes, PATH_NEAREST_NODES, -2, PATH_NEAREST_NODE_DIST,
											  vNormal, fDist, iPlaneCount, &returnCount );
	if ( !pNodeTo ) {
		return 0;
	}
	info.m_pNodeTo = pNodeTo;
	info.m_vCylinderPos[0] = vCylinderPos[0];
	info.m_vCylinderPos[1] = vCylinderPos[1];
	info.m_fCylinderRadiusSqrd = fCylinderRadiusSqrd;
	info.m_fCylinderHalfHeightSqrd = fCylinderHalfHeightSqrd;
	info.m_iPlaneCount = iPlaneCount;
	info.m_vNormal = vNormal;
	info.m_fDist = fDist;
	if ( info.IgnoreNode( pNodeFrom ) ) {
		return 0;
	}
	return Path_AStarAlgorithm( pPath, eTeam, vStartPos, pNodeFrom, vGoalPos, 1, bAllowNegotiationLinks, info );
}

// the first node, from the enemy outward, that the attacker's node can see
class CustomSearchInfo_CouldAttack {
public:
	pathnode_t *m_pAttackNode;
	pathnode_t *m_pNodeFound;

	bool PathComplete( pathnode_t *pNode, const float *vGoalPos ) {
		if ( pNode != m_pAttackNode && !Path_NodesVisible( pNode, m_pAttackNode ) ) {
			return false;
		}
		m_pNodeFound = pNode;
		return true;
	}
	float EvaluateHeuristic( pathnode_t *pNode, const float *vGoalPos ) {
		return 0;
	}
	bool IgnoreNode( pathnode_t *pNode ) {
		return false;
	}
};

/*
=================
Path_FindFacingNode

The node the enemy will likely come through where self can see it
=================
*/
pathnode_t * __stdcall Path_FindFacingNode( sentient_info_t *pInfo, sentient_t *self, sentient_t *enemy ) {
	pathnode_t *pEnemyNode;
	int returnCount;
	CustomSearchInfo_CouldAttack info;
	vec3_t vEnemyPos;
	vec3_t vSelfPos;
	pathsort_t nodes[PATH_NEAREST_NODES];

	info.m_pAttackNode = Sentient_NearestNode( self, NULL, NULL, 0 );
	if ( !info.m_pAttackNode ) {
		return NULL;
	}

	if ( pInfo ) {
		if ( !pInfo->bLastKnownNodeValid ) {
			pInfo->pLastKnownNode = Path_NearestNode( pInfo->vLastKnownPos, nodes, PATH_NEAREST_NODES, -2,
													  PATH_NEAREST_NODE_DIST, &returnCount );
			pInfo->bLastKnownNodeValid = 1;
		}
		pEnemyNode = pInfo->pLastKnownNode;
		if ( !pEnemyNode ) {
			pEnemyNode = Sentient_NearestNode( enemy, NULL, NULL, 0 );
		}
	} else {
		pEnemyNode = Sentient_NearestNode( enemy, NULL, NULL, 0 );
	}
	if ( !pEnemyNode ) {
		return NULL;
	}

	if ( Path_NodesVisible( pEnemyNode, info.m_pAttackNode ) ) {
		return pEnemyNode;
	}

	VectorCopy( self->ent->r.currentOrigin, vSelfPos );
	if ( pInfo ) {
		VectorCopy( pInfo->vLastKnownPos, vEnemyPos );
	} else {
		VectorCopy( enemy->ent->r.currentOrigin, vEnemyPos );
	}
	if ( !Path_AStarAlgorithm( (path_t *)NULL, enemy->eTeam, vEnemyPos, pEnemyNode, vSelfPos, 0, 1, info ) ) {
		return NULL;
	}
	return info.m_pNodeFound;
}

/*
==============================================================================

PATH EDITING

==============================================================================
*/

/*
=================
Path_TrimLastNodes

Drops the first iNodeCount points from the goal end
=================
*/
static void Path_TrimLastNodes( path_t *pPath, int iNodeCount ) {
	if ( !iNodeCount ) {
		return;
	}

	pPath->wPathLen -= iNodeCount;
	pPath->wOrigPathLen -= iNodeCount;
	if ( pPath->wDodgeCount >= 0 ) {
		pPath->wDodgeCount -= iNodeCount;
		if ( pPath->wDodgeCount < 0 ) {
			pPath->wDodgeCount = 0;
		}
	}
	pPath->lookaheadNextNode -= iNodeCount;
	if ( pPath->lookaheadNextNode < 0 ) {
		pPath->lookaheadNextNode = 0;
		pPath->fLookaheadDistToNextNode = 0;
	}
	pPath->wNegotiationStartNode -= iNodeCount;
	if ( pPath->wNegotiationStartNode < 0 ) {
		pPath->wNegotiationStartNode = 0;
	}

	if ( pPath->wPathLen > 1 ) {
		memmove( pPath->pts, &pPath->pts[iNodeCount], pPath->wOrigPathLen * sizeof( pathpoint_t ) );
	} else {
		VectorCopy( pPath->vCurrPoint, pPath->pts[0].vOrigPoint );
		pPath->wOrigPathLen = 1;
		pPath->fCurrLength = 0;
		pPath->pts[0].iNodeNum = -1;
		pPath->pts[0].fOrigLength = 0;
		pPath->pts[0].fDir2D[0] = 0;
		pPath->pts[0].fDir2D[1] = 0;
	}

	VectorCopy( pPath->pts[0].vOrigPoint, pPath->vFinalGoal );
	pPath->flags &= ~PF_TRUNCATED;
	pPath->iPathEndTime = 0;
}

/*
=================
Path_ClipToCylinder

Cuts the path where it leaves the cylinder; qfalse if the actor is outside it
=================
*/
int __stdcall Path_ClipToCylinder( path_t *pPath, const float *vOrigin, float fRadius, float fHalfHeight ) {
	int i;
	short iPathLen;
	vec3_t vDelta;
	float fRadiusSqrd;
	float fHalfHeightSqrd;
	float fDistSqrd;
	float fDot;
	float fDisc;
	float fSqrt;
	float fInvLength;
	float fFrac;
	float fFracZ;
	float fDiff;
	float fDist;

	fRadiusSqrd = fRadius * fRadius;
	if ( !pPath->wPathLen ) {
		return 1;
	}
	VectorSubtract( vOrigin, pPath->vCurrPoint, vDelta );
	if ( !( vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] > fRadiusSqrd ) ) {
		fHalfHeightSqrd = fHalfHeight * fHalfHeight;
		if ( !( vDelta[2] * vDelta[2] > fHalfHeightSqrd ) ) {
			for ( i = pPath->wPathLen - 2; i >= 0; i-- ) {
				VectorSubtract( vOrigin, pPath->pts[i].vOrigPoint, vDelta );
				fDistSqrd = vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] - fRadiusSqrd;
				if ( fDistSqrd <= 0 && vDelta[2] * vDelta[2] <= fHalfHeightSqrd ) {
					continue;
				}

				if ( fDistSqrd > 0 ) {
					fDot = ( vDelta[1] * pPath->pts[i].fDir2D[1] + vDelta[0] * pPath->pts[i].fDir2D[0] );
					fDisc = fDot * fDot - fDistSqrd;
					if ( fDisc < 0 && fDisc > -0.001f ) {
						fDisc = 0;
					}
					fSqrt = sqrt( fDisc );
					fInvLength = 1.0f / pPath->pts[i].fOrigLength;
					fFrac = ( -fDot - fSqrt ) * fInvLength;
					if ( fFrac < -0.001f ) {
						fFrac = ( fSqrt - fDot ) * fInvLength;
					}
				} else {
					fFrac = 0;
				}

				if ( vDelta[2] > fHalfHeight ) {
					fFracZ = ( vDelta[2] - fHalfHeight ) / ( pPath->pts[i + 1].vOrigPoint[2] - pPath->pts[i].vOrigPoint[2] );
					if ( fFrac < fFracZ ) {
						fFrac = fFracZ;
					}
				} else if ( -fHalfHeight > vDelta[2] ) {
					fFracZ = ( vDelta[2] + fHalfHeight ) / ( pPath->pts[i + 1].vOrigPoint[2] - pPath->pts[i].vOrigPoint[2] );
					if ( fFrac < fFracZ ) {
						fFrac = fFracZ;
					}
				}

				if ( fFrac <= 0.001f ) {
					Path_TrimLastNodes( pPath, i );
					return 1;
				}

				if ( pPath->lookaheadNextNode == i ) {
					pPath->fLookaheadDistToNextNode -= fFrac * pPath->pts[i].fOrigLength;
					if ( pPath->fLookaheadDistToNextNode < 0 ) {
						pPath->fLookaheadDistToNextNode = 0;
					}
				}

				if ( fFrac >= 0.999f || pPath->wNegotiationStartNode - 1 == i ) {
					Path_TrimLastNodes( pPath, i + 1 );
					return 1;
				}

				Path_TrimLastNodes( pPath, i );
				iPathLen = pPath->wPathLen;
				pPath->pts[0].iNodeNum = -1;
				if ( iPathLen <= 1 ) {
					return 1;
				}

				VectorSubtract( pPath->pts[1].vOrigPoint, pPath->pts[0].vOrigPoint, vDelta );
				VectorMA( pPath->pts[0].vOrigPoint, fFrac, vDelta, pPath->pts[0].vOrigPoint );
				fDist = VectorDistance2D( pPath->pts[0].vOrigPoint, pPath->pts[1].vOrigPoint );
				fDiff = pPath->pts[0].fOrigLength - fDist;
				pPath->pts[0].fOrigLength = fDist;
				VectorCopy( pPath->pts[0].vOrigPoint, pPath->vFinalGoal );
				pPath->flags &= ~PF_TRUNCATED;
				pPath->iPathEndTime = 0;
				if ( !pPath->lookaheadNextNode ) {
					pPath->fLookaheadDistToNextNode -= fDiff;
					if ( pPath->fLookaheadDistToNextNode < 0 ) {
						pPath->fLookaheadDistToNextNode = 0;
					}
				}
				if ( iPathLen == 2 ) {
					pPath->fCurrLength = VectorDistance2D( pPath->pts[0].vOrigPoint, pPath->vCurrPoint );
					if ( pPath->fCurrLength == 0 ) {
						pPath->vCurrPoint[2] = pPath->pts[0].vOrigPoint[2];
						pPath->wPathLen = 1;
						pPath->wDodgeCount = 0;
						pPath->lookaheadNextNode = 0;
						pPath->fLookaheadDistToNextNode = 0;
					}
				}
				return 1;
			}
			return 1;
		}
	}
	return 0;
}

/*
=================
Path_BeginTrim
=================
*/
int Path_BeginTrim( path_t *pPath, path_trim_t *pTrim ) {
	if ( !pPath->wPathLen ) {
		return 0;
	}
	pTrim->iDelta = -2;
	pTrim->iIndex = pPath->wPathLen + 1;
	return 1;
}

/*
=================
Path_TrimToSeePoint

One step of the search for the last path point self can see; qfalse when done
=================
*/
int __stdcall Path_TrimToSeePoint( path_t *pPath, path_trim_t *pTrim, actor_t *self, float fMaxDistSqrd,
						 int iIgnoreEntNum, const float *vEyePos ) {
	int iIndex;
	int bCurrPoint;
	vec3_t vPoint;

	if ( pPath->wPathLen <= 0 ) {
		return 0;
	}

	iIndex = pTrim->iDelta + pTrim->iIndex;
	bCurrPoint = iIndex == pPath->wPathLen - 1;
	if ( !bCurrPoint ) {
		vPoint[0] = pPath->pts[iIndex].vOrigPoint[0];
		vPoint[1] = pPath->pts[iIndex].vOrigPoint[1];
		vPoint[2] = pPath->pts[iIndex].vOrigPoint[2] + actorEyeHeight;
	} else {
		vPoint[0] = pPath->vCurrPoint[0];
		vPoint[1] = pPath->vCurrPoint[1];
		vPoint[2] = pPath->vCurrPoint[2] + actorEyeHeight;
	}

	if ( Actor_CanSeePointFrom( self, vPoint, vEyePos, fMaxDistSqrd, iIgnoreEntNum ) ) {
		if ( pTrim->iDelta == -2 && !bCurrPoint ) {
			pTrim->iIndex = iIndex;
			pTrim->iDelta = 1;
			return 1;
		}
		Path_TrimLastNodes( pPath, iIndex );
		return 0;
	}

	if ( pTrim->iDelta == 1 ) {
		Path_TrimLastNodes( pPath, pTrim->iIndex );
		return 0;
	}
	if ( !iIndex ) {
		Actor_ClearPath( self );
		return 0;
	}
	pTrim->iIndex = iIndex;
	if ( iIndex == 1 ) {
		pTrim->iDelta = -1;
	}
	return 1;
}

/*
=================
Path_Copy
=================
*/
void Path_Copy( path_t *pDest, const path_t *pSrc ) {
	memcpy( pDest->pts, pSrc->pts, pSrc->wOrigPathLen * sizeof( pathpoint_t ) );
	memcpy( &pDest->wPathLen, &pSrc->wPathLen, sizeof( path_t ) - offsetof( path_t, wPathLen ) );
}

/*
=================
Path_Begin
=================
*/
void Path_Begin( path_t *pPath ) {
	memset( pPath, 0, sizeof( *pPath ) );
	pPath->fLookaheadAmount = 32768.0f;
	pPath->wDodgeEntity = ENTITYNUM_NONE;
}

/*
=================
Path_Clear
=================
*/
void Path_Clear( path_t *pPath ) {
	pPath->wPathLen = 0;
	pPath->wOrigPathLen = 0;
}

/*
=================
Path_Exists
=================
*/
qboolean Path_Exists( const path_t *pPath ) {
	return pPath->wPathLen > 0;
}

/*
=================
Path_CompleteLookahead
=================
*/
int Path_CompleteLookahead( const path_t *pPath ) {
	return pPath->flags & PF_COMPLETE_LOOKAHEAD;
}

/*
=================
Path_AttemptedCompleteLookahead
=================
*/
qboolean Path_AttemptedCompleteLookahead( const path_t *pPath ) {
	return ( pPath->flags & PF_ATTEMPTED_COMPLETE_LOOKAHEAD ) != 0;
}

/*
=================
Path_UsesObstacleNegotiation
=================
*/
qboolean Path_UsesObstacleNegotiation( const path_t *pPath ) {
	return pPath->wNegotiationStartNode > 0;
}

/*
=================
Path_AllowsObstacleNegotiation
=================
*/
qboolean Path_AllowsObstacleNegotiation( const path_t *pPath ) {
	return ( pPath->flags & PF_ALLOW_NEGOTIATION ) != 0;
}

/*
=================
Path_GetObstacleNegotiationScript
=================
*/
void __stdcall Path_GetObstacleNegotiationScript( const path_t *pPath, scr_animscript_t *pAnimScript, float *pfAngle ) {
	pathnode_t *pNode;

	pNode = &g_path.nodes[pPath->pts[pPath->wNegotiationStartNode].iNodeNum];
	pAnimScript->func = pNode->animscriptfunc;
	Scr_SetString( &pAnimScript->name, pNode->animscript );
	*pfAngle = pNode->fAngle;
}

/*
=================
Path_GetFinalGoal
=================
*/
void Path_GetFinalGoal( const path_t *pPath, vec3_t vGoalOut ) {
	VectorCopy( pPath->vFinalGoal, vGoalOut );
}

/*
=================
Path_NeedsReevaluation
=================
*/
qboolean __stdcall Path_NeedsReevaluation( const path_t *pPath, const vec3_t vGoalPos, float fGoalRadiusSqrd ) {
	vec3_t vDelta;

	VectorCopy( pPath->vFinalGoal, vDelta );
	VectorSubtract( vDelta, vGoalPos, vDelta );
	if ( vDelta[2] * vDelta[2] + vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] > fGoalRadiusSqrd + 0.001f ) {
		return qtrue;
	}
	return ( pPath->flags & PF_TRUNCATED ) && 4 * pPath->wPathLen <= pPath->wOrigPathLen;
}

/*
=================
Path_GetMovementDelta
=================
*/
void __stdcall Path_GetMovementDelta( path_t *pPath, const float *vStartPos, float fMoveDist, float *vDeltaOut,
							int bReduceLookaheadAmount ) {
	float fDot;
	float fScale;
	float fDist;

	Path_UpdateLookahead( pPath, vStartPos, bReduceLookaheadAmount, 0 );
	fDot = pPath->forwardLookaheadDir2D[1] * pPath->lookaheadDir[1]
		 + pPath->forwardLookaheadDir2D[0] * pPath->lookaheadDir[0];
	if ( fDot < 0.000001f ) {
		fDot = 0.000001f;
	}
	fScale = exp( log( fDot ) * 0.333f );
	if ( fScale < 0.6f ) {
		fScale = 0.6f;
	}
	fDist = fScale * fMoveDist;
	if ( fDist > pPath->fLookaheadDist ) {
		fDist = pPath->fLookaheadDist;
	}
	VectorScale( pPath->lookaheadDir, fDist, vDeltaOut );
}

/*
=================
Path_GetMovementDir2D
=================
*/
void Path_GetMovementDir2D( const path_t *pPath, float *vDirOut ) {
	vDirOut[0] = pPath->lookaheadDir[0];
	vDirOut[1] = pPath->lookaheadDir[1];
}

/*
=================
Path_EncroachesPoint2D

qtrue if the path ahead passes within the radius of vPoint
=================
*/
qboolean __stdcall Path_EncroachesPoint2D( const path_t *pPath, const float *vStartPos, const float *vPoint,
								 float fRadiusSqrd ) {
	int i;
	float fDot;
	float fLength;
	float vDelta[2];
	int iNode;
	const float *vDir;

	vDelta[0] = vStartPos[0] + pPath->lookaheadDir[0] * ( pPath->fLookaheadDist );
	vDelta[1] = vStartPos[1] + pPath->lookaheadDir[1] * ( pPath->fLookaheadDist );
	vDelta[0] = vPoint[0] - vDelta[0];
	vDelta[1] = vPoint[1] - vDelta[1];
	fDot = vDelta[1] * pPath->lookaheadDir[0] - vDelta[0] * pPath->lookaheadDir[1];
	if ( fDot * fDot < fRadiusSqrd ) {
		fDot = vDelta[1] * pPath->lookaheadDir[1] + vDelta[0] * pPath->lookaheadDir[0];
		if ( fDot < 0 ) {
			if ( vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] < fRadiusSqrd ) {
				return qtrue;
			}
		} else {
			if ( fDot <= pPath->fLookaheadDist ) {
				return qtrue;
			}
			if ( VectorDistanceSquared2D( vPoint, vStartPos ) < fRadiusSqrd ) {
				return qtrue;
			}
		}
	}

	fLength = pPath->fLookaheadDistToNextNode;
	if ( fLength != 0 ) {
		iNode = pPath->lookaheadNextNode;
		vDir = pPath->pts[iNode].fDir2D;
		vDelta[0] = vPoint[0] - pPath->pts[iNode].vOrigPoint[0];
		vDelta[1] = vPoint[1] - pPath->pts[iNode].vOrigPoint[1];
		fDot = vDelta[1] * vDir[0] - vDelta[0] * vDir[1];
		if ( fDot * fDot < fRadiusSqrd ) {
			fDot = vDelta[1] * vDir[1] + vDelta[0] * vDir[0];
			if ( fDot < 0 ) {
				if ( vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] < fRadiusSqrd ) {
					return qtrue;
				}
			} else {
				if ( fDot <= fLength ) {
					return qtrue;
				}
				vDelta[0] = fLength * vDir[0] + vDelta[0];
				vDelta[1] = fLength * vDir[1] + vDelta[1];
				if ( vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] < fRadiusSqrd ) {
					return qtrue;
				}
			}
		}
	}

	for ( i = pPath->lookaheadNextNode - 1; i >= 0; i-- ) {
		vDir = pPath->pts[i].fDir2D;
		vDelta[0] = vPoint[0] - pPath->pts[i].vOrigPoint[0];
		vDelta[1] = vPoint[1] - pPath->pts[i].vOrigPoint[1];
		fDot = vDelta[1] * vDir[0] - vDelta[0] * vDir[1];
		if ( fDot * fDot >= fRadiusSqrd ) {
			continue;
		}
		fDot = vDelta[1] * vDir[1] + vDelta[0] * vDir[0];
		if ( fDot < 0 ) {
			if ( vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] < fRadiusSqrd ) {
				return qtrue;
			}
		} else {
			fLength = pPath->pts[i].fOrigLength;
			if ( fDot <= fLength ) {
				return qtrue;
			}
			vDelta[0] = fLength * vDir[0] + vDelta[0];
			vDelta[1] = fLength * vDir[1] + vDelta[1];
			if ( vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] < fRadiusSqrd ) {
				return qtrue;
			}
		}
	}
	return qfalse;
}

/*
=================
Path_DistanceGreaterThan
=================
*/
qboolean __stdcall Path_DistanceGreaterThan( const path_t *pPath, float fDist ) {
	int i;
	float fTotal;

	if ( pPath->wNegotiationStartNode ) {
		return qtrue;
	}
	fTotal = pPath->fLookaheadDistToNextNode + pPath->fLookaheadDist;
	if ( fTotal > fDist ) {
		return qtrue;
	}
	if ( !pPath->lookaheadNextNode ) {
		return qfalse;
	}
	i = pPath->lookaheadNextNode - 1;
	if ( i == pPath->wPathLen - 2 ) {
		fTotal += pPath->fCurrLength;
		if ( fTotal > fDist ) {
			return qtrue;
		}
		i--;
	}
	for ( ; i >= 0; i-- ) {
		fTotal += pPath->pts[i].fOrigLength;
		if ( fTotal > fDist ) {
			return qtrue;
		}
	}
	return qfalse;
}

/*
==============================================================================

LOOKAHEAD

==============================================================================
*/

/*
=================
Path_ReduceLookaheadAmount
=================
*/
static void Path_ReduceLookaheadAmount( path_t *pPath ) {
	if ( pPath->flags & PF_LOOKAHEAD_GROWING ) {
		pPath->fLookaheadAmount = ( pPath->fLookaheadAmount - 6.4f ) * 0.75f;
	} else {
		pPath->fLookaheadAmount = ( pPath->fLookaheadAmount - 12.8f ) * 0.5625f;
	}
	if ( pPath->fLookaheadAmount < 0.001f ) {
		pPath->fLookaheadAmount = 0.001f;
	}
	pPath->flags &= ~( PF_COMPLETE_LOOKAHEAD | PF_LOOKAHEAD_GROWING );
}

/*
=================
Path_FailedLookahead
=================
*/
qboolean Path_FailedLookahead( const path_t *pPath ) {
	return pPath->fLookaheadAmount <= 0.001f;
}

/*
=================
Path_IncreaseLookaheadAmount
=================
*/
static void Path_IncreaseLookaheadAmount( path_t *pPath ) {
	if ( pPath->flags & PF_LOOKAHEAD_GROWING ) {
		pPath->fLookaheadAmount = pPath->fLookaheadAmount / 0.85f + 6.4f;
		if ( pPath->fLookaheadAmount > 65536.0f ) {
			pPath->fLookaheadAmount = 65536.0f;
		}
	}
	pPath->flags |= PF_LOOKAHEAD_GROWING;
}

/*
=================
Path_PredictionTrace

Walks an actor-sized capsule from vStartPos toward vEndPos, stepping down at
each hit; qtrue if it got there
=================
*/
qboolean __stdcall Path_PredictionTrace( const float *vStartPos, const float *vEndPos, int iDodgeEntity, int entityIgnore,
							   int mask, float *vTraceEndPos ) {
	actor_t *pHitActor;
	trace_t trace;
	vec3_t vStart;
	vec3_t vEnd;
	vec3_t vDown;
	vec3_t mins;
	vec3_t maxs;

	mins[0] = -15.0f;
	mins[1] = -15.0f;
	maxs[0] = 15.0f;
	maxs[1] = 15.0f;
	vEnd[0] = vEndPos[0];
	mins[2] = 18.0f;
	maxs[2] = 72.0f;
	vEnd[1] = vEndPos[1];
	vEnd[2] = vStartPos[2];
	if ( iDodgeEntity != ENTITYNUM_NONE && trap_SightTraceToEntity( vStartPos, mins, maxs, vEnd, iDodgeEntity, -1 ) ) {
		VectorCopy( vStartPos, vTraceEndPos );
		return qfalse;
	}

	VectorCopy( vStartPos, vStart );
	while ( 1 ) {
		trap_TraceCapsule( &trace, vStart, mins, maxs, vEnd, entityIgnore, mask );
		if ( !trace.allsolid && trace.fraction == 1.0f ) {
			// clear: step down onto the ground at the end
			vStart[0] = trace.endpos[0];
			vStart[1] = trace.endpos[1];
			vDown[0] = vStart[0];
			vDown[1] = vStart[1];
			vDown[2] = vStart[2] - 72.0f;
			trap_TraceCapsule( &trace, vStart, mins, maxs, vDown, entityIgnore, mask );
			if ( trace.endpos[2] >= vStart[2] && trace.fraction != 1.0f && trace.normal[2] < 0.7f ) {
				goto blocked;
			}
			vTraceEndPos[0] = trace.endpos[0];
			vTraceEndPos[1] = trace.endpos[1];
			vTraceEndPos[2] = trace.endpos[2] + 18.0f;
			return fabs( vTraceEndPos[2] - vEndPos[2] ) < 72.0f;
		}
		if ( level.gentities[trace.entityNum].sentient ) {
			pHitActor = level.gentities[trace.entityNum].actor;
			if ( !pHitActor ) {
				goto blocked;
			}
			if ( pHitActor->eAnimMode != AI_ANIM_MOVE_CODE ) {
				if ( !pHitActor->pPileUpActor || pHitActor->pPileUpActor->ent->s.number != entityIgnore ) {
					goto blocked;
				}
			}
			mask &= ~0x4000;
		} else {
			if ( VectorDistanceSquared2D( trace.endpos, vStart ) < 225.0f ) {
				goto blocked;
			}
		}
		vStart[0] = trace.endpos[0];
		vStart[1] = trace.endpos[1];
		vDown[0] = vStart[0];
		vDown[1] = vStart[1];
		vDown[2] = vStart[2] - 72.0f;
		trap_TraceCapsule( &trace, vStart, mins, maxs, vDown, entityIgnore, mask );
		if ( trace.endpos[2] >= vStart[2] && trace.fraction != 1.0f && trace.normal[2] < 0.7f ) {
			goto blocked;
		}
		vStart[2] = trace.endpos[2] + 18.0f;
		vEnd[2] = vStart[2];
	}

blocked:
	VectorCopy( trace.endpos, vTraceEndPos );
	return qfalse;
}

/*
=================
Path_UpdateLookaheadAmount
=================
*/
static void __stdcall Path_UpdateLookaheadAmount( path_t *pPath, const float *vStartPos, const float *vLookaheadPos,
										int bReduceLookaheadAmount, float fLookaheadDistToNextNode,
										int lookaheadNextNode ) {
	int iDodgeEntity;
	int mask;
	float fLength;
	float fDist;
	vec3_t vTraceEndPos;

	if ( pPath->lookaheadNextNode >= pPath->wPathLen - 1 ) {
		pPath->fLookaheadDistToNextNode = 0;
		pPath->lookaheadNextNode = pPath->wPathLen - 1;
	}

	if ( bReduceLookaheadAmount ) {
		Path_ReduceLookaheadAmount( pPath );
	} else {
		iDodgeEntity = ENTITYNUM_NONE;
		mask = 0x820011;
		if ( pPath->wDodgeCount && pPath->wDodgeEntity != ENTITYNUM_NONE ) {
			if ( level.gentities[pPath->wDodgeEntity].actor ) {
				iDodgeEntity = pPath->wDodgeEntity;
			} else {
				mask = 0x2820011;
			}
		}
		if ( !Path_PredictionTrace( vStartPos, vLookaheadPos, iDodgeEntity, ENTITYNUM_NONE, mask, vTraceEndPos ) ) {
			if ( pPath->lookaheadNextNode != pPath->wPathLen - 2 ) {
				fLength = pPath->pts[pPath->lookaheadNextNode].fOrigLength;
			} else {
				fLength = pPath->fCurrLength;
			}
			if ( ( pPath->flags & PF_LOOKAHEAD_GROWING ) && pPath->lookaheadNextNode < pPath->wPathLen
				 && fLength >= pPath->fLookaheadDistToNextNode ) {
				// keep the old lookahead
				Path_ReduceLookaheadAmount( pPath );
				return;
			}
			Path_ReduceLookaheadAmount( pPath );
		} else {
			Path_IncreaseLookaheadAmount( pPath );
		}
	}

	VectorSubtract( vLookaheadPos, vStartPos, pPath->lookaheadDir );
	fDist = VectorNormalize2D( pPath->lookaheadDir );
	pPath->fLookaheadDist = fDist;
	pPath->lookaheadDir[2] = fDist != 0 ? pPath->lookaheadDir[2] / fDist : 0.0f;
	pPath->fLookaheadDistToNextNode = fLookaheadDistToNextNode;
	pPath->lookaheadNextNode = lookaheadNextNode;
}

/*
=================
Path_IsTrimmed
=================
*/
qboolean Path_IsTrimmed( const path_t *pPath ) {
	const pathpoint_t *pt;

	if ( pPath->wPathLen - 1 <= pPath->wNegotiationStartNode ) {
		return qfalse;
	}
	pt = &pPath->pts[pPath->wPathLen - 1];
	if ( pt->iNodeNum < 0 ) {
		return qfalse;
	}
	if ( pPath->pts[pPath->wPathLen - 2].iNodeNum < 0 ) {
		return qfalse;
	}
	if ( pPath->flags & PF_LOST ) {
		return qfalse;
	}
	if ( Path_FailedLookahead( pPath ) ) {
		return qfalse;
	}
	if ( pPath->wPathLen == pPath->wOrigPathLen && pPath->vCurrPoint[0] == pt->vOrigPoint[0]
		 && pPath->vCurrPoint[1] == pt->vOrigPoint[1] && pPath->vCurrPoint[2] == pt->vOrigPoint[2] ) {
		return qfalse;
	}
	return qtrue;
}

/*
=================
Path_TrimCompletedPath

Drops the part of the path behind the actor
=================
*/
static void __stdcall Path_TrimCompletedPath( path_t *pPath, const float *vStartPos ) {
	int i;
	int bFirst;
	pathpoint_t *pt;
	pathpoint_t *pNext;
	float vDelta[2];
	float fDot;
	float fPrevDot;
	float fLength;
	float fFrac;
	float fTrim;

	bFirst = qtrue;
	for ( i = pPath->wPathLen - 2; i >= pPath->wNegotiationStartNode; i--, bFirst = qfalse ) {
		pt = &pPath->pts[i];
		vDelta[0] = pt->vOrigPoint[0] - vStartPos[0];
		vDelta[1] = pt->vOrigPoint[1] - vStartPos[1];
		fDot = vDelta[1] * pPath->lookaheadDir[1] + vDelta[0] * pPath->lookaheadDir[0];
		if ( fDot <= 0 ) {
			continue;
		}

		pNext = &pPath->pts[i + 1];
		if ( !bFirst ) {
			vDelta[0] = pNext->vOrigPoint[0] - vStartPos[0];
			vDelta[1] = pNext->vOrigPoint[1] - vStartPos[1];
			fLength = pt->fOrigLength;
		} else {
			vDelta[0] = pPath->vCurrPoint[0] - vStartPos[0];
			vDelta[1] = pPath->vCurrPoint[1] - vStartPos[1];
			fLength = pPath->fCurrLength;
		}
		fPrevDot = vDelta[1] * pPath->lookaheadDir[1] + vDelta[0] * pPath->lookaheadDir[0];
		fFrac = fPrevDot / ( fPrevDot - fDot );
		fTrim = fLength * fFrac;
		if ( fTrim >= fLength ) {
			if ( i <= pPath->wNegotiationStartNode ) {
				return;
			}
			VectorCopy( pt->vOrigPoint, pPath->vCurrPoint );
			i--;
			pPath->fCurrLength = pPath->pts[i].fOrigLength;
		} else if ( !bFirst ) {
			pPath->vCurrPoint[0] = fTrim * pt->fDir2D[0] + pNext->vOrigPoint[0];
			pPath->vCurrPoint[1] = fTrim * pt->fDir2D[1] + pNext->vOrigPoint[1];
			pPath->vCurrPoint[2] = ( pt->vOrigPoint[2] - pNext->vOrigPoint[2] ) * fFrac + pNext->vOrigPoint[2];
			pPath->fCurrLength = pt->fOrigLength - fTrim;
		} else {
			pPath->vCurrPoint[0] = fTrim * pt->fDir2D[0] + pPath->vCurrPoint[0];
			pPath->vCurrPoint[1] = fTrim * pt->fDir2D[1] + pPath->vCurrPoint[1];
			pPath->vCurrPoint[2] = ( pt->vOrigPoint[2] - pPath->vCurrPoint[2] ) * fFrac + pPath->vCurrPoint[2];
			pPath->fCurrLength = pPath->fCurrLength - fTrim;
		}

		if ( pPath->wDodgeCount < 0 ) {
			pPath->wPathLen = i + 2;
		} else {
			pPath->wDodgeCount -= pPath->wPathLen;
			pPath->wPathLen = i + 2;
			pPath->wDodgeCount += pPath->wPathLen;
			if ( pPath->wDodgeCount < 0 ) {
				pPath->wDodgeCount = 0;
			}
		}
		return;
	}
}

/*
=================
Path_BacktrackCompletedPath

The actor went back past vCurrPoint: puts the path behind it back
=================
*/
static void Path_BacktrackCompletedPath( path_t *pPath, const float *vStartPos ) {
	int i;
	pathpoint_t *pt;
	pathpoint_t *pPrev;
	float fMaxAmount;
	float fAmount;
	float fArea;
	float fSegAmount;
	float vDelta[2];
	float fDot;
	float fPrevDot;
	float fFrac;
	float fTrim;

	fMaxAmount = pPath->fLookaheadAmount * ( 1.0f / 0.85f - 1.0f );
	i = pPath->wPathLen - 1;
	pPrev = &pPath->pts[i - 1];
	vDelta[0] = pPrev->vOrigPoint[0] - vStartPos[0];
	vDelta[1] = pPrev->vOrigPoint[1] - vStartPos[1];
	fArea = PM_FloatAbs( vDelta[1] * pPrev->fDir2D[0] - vDelta[0] * pPrev->fDir2D[1] );
	fAmount = -( fArea * pPath->fCurrLength );

	while ( 1 ) {
		pt = &pPath->pts[i];
		vDelta[0] = pt->vOrigPoint[0] - vStartPos[0];
		vDelta[1] = pt->vOrigPoint[1] - vStartPos[1];
		if ( vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] > 65536.0f ) {
			pPath->flags |= PF_LOST;
			break;
		}
		fDot = vDelta[1] * pPath->lookaheadDir[1] + vDelta[0] * pPath->lookaheadDir[0];
		if ( fDot > 0 ) {
			fSegAmount = fArea * pPrev->fOrigLength;
			fAmount += fSegAmount;
			if ( fAmount >= fMaxAmount ) {
				fFrac = ( fAmount - fMaxAmount ) / fSegAmount;
				fAmount -= fSegAmount;
				goto partial;
			}
			i++;
			if ( i >= pPath->wOrigPathLen ) {
				pPath->fCurrLength = pPrev->fOrigLength;
				VectorCopy( pt->vOrigPoint, pPath->vCurrPoint );
				pPath->wPathLen = pPath->wOrigPathLen;
				goto addAmount;
			}
			pPrev = pt;
			fArea = PM_FloatAbs( vDelta[1] * pPrev->fDir2D[0] - vDelta[0] * pPrev->fDir2D[1] );
		} else {
			vDelta[0] = pPrev->vOrigPoint[0] - vStartPos[0];
			vDelta[1] = pPrev->vOrigPoint[1] - vStartPos[1];
			fPrevDot = vDelta[1] * pPath->lookaheadDir[1] + vDelta[0] * pPath->lookaheadDir[0];
			if ( fPrevDot > 0 ) {
				fFrac = fDot / ( fDot - fPrevDot );
				goto partial;
			}
			break;
		}
	}

	VectorCopy( pPrev->vOrigPoint, pPath->vCurrPoint );
	pPath->fCurrLength = i > pPath->wNegotiationStartNode + 1 ? pPath->pts[i - 2].fOrigLength : 0;
	fAmount += fArea * pPrev->fOrigLength;
	pPath->wPathLen = i;
	goto addAmount;

partial:
	fTrim = fFrac * pPrev->fOrigLength;
	if ( fTrim >= pPrev->fOrigLength ) {
		i--;
		if ( i <= pPath->wNegotiationStartNode ) {
			return;
		}
		VectorCopy( pPrev->vOrigPoint, pPath->vCurrPoint );
		pPath->fCurrLength = pPath->pts[i - 1].fOrigLength;
		goto setPathLen;
	}
	pPath->fCurrLength = pPrev->fOrigLength - fTrim;
	fAmount += pPath->fCurrLength * fArea;
	pPath->vCurrPoint[0] = fTrim * pPrev->fDir2D[0] + pt->vOrigPoint[0];
	pPath->vCurrPoint[1] = fTrim * pPrev->fDir2D[1] + pt->vOrigPoint[1];
	pPath->vCurrPoint[2] = ( pPrev->vOrigPoint[2] - pt->vOrigPoint[2] ) * fFrac + pt->vOrigPoint[2];

setPathLen:
	pPath->wPathLen = i + 1;

addAmount:
	if ( fAmount <= 0 ) {
		return;
	}
	if ( !( pPath->flags & PF_LOOKAHEAD_GROWING ) ) {
		fAmount *= 0.75f;
	}
	pPath->fLookaheadAmount += fAmount;
	if ( pPath->fLookaheadAmount > 65536.0f ) {
		pPath->fLookaheadAmount = 65536.0f;
	}
}

/*
=================
Path_CalcLookahead

Finds the point on the path the lookahead amount reaches
=================
*/
static void __stdcall Path_CalcLookahead( path_t *pPath, const float *vStartPos, int bReduceLookaheadAmount ) {
	int iPathLen;
	int iNegotiationStartNode;
	int i;
	pathpoint_t *pt;
	float vDelta[2];
	float fTotal;
	float fFirst;
	float fLookaheadAmount;
	float fArea;
	float fLength;
	float fBack;
	vec3_t vLookaheadPos;

	iPathLen = pPath->wPathLen;
	iNegotiationStartNode = pPath->wNegotiationStartNode;
	fTotal = 0;
	fLookaheadAmount = pPath->fLookaheadAmount;
	fFirst = 1.0f;
	for ( i = iPathLen - 2; i >= pPath->wNegotiationStartNode; i--, fFirst = 0 ) {
		pt = &pPath->pts[i];
		vDelta[0] = pt->vOrigPoint[0] - vStartPos[0];
		vDelta[1] = pt->vOrigPoint[1] - vStartPos[1];
		fArea = PM_FloatAbs( vDelta[1] * pt->fDir2D[0] - vDelta[0] * pt->fDir2D[1] );
		if ( fFirst == 0 ) {
			fLength = pt->fOrigLength;
		} else {
			fLength = pPath->fCurrLength;
		}
		fTotal += fArea * fLength;
		if ( fTotal < fLookaheadAmount ) {
			continue;
		}

		fBack = ( fTotal - fLookaheadAmount ) / fArea;
		if ( fBack > fLength ) {
			fBack = fLength;
		}
		vLookaheadPos[0] = pt->vOrigPoint[0] - fBack * pt->fDir2D[0];
		vLookaheadPos[1] = pt->vOrigPoint[1] - fBack * pt->fDir2D[1];
		if ( fFirst == 0 ) {
			vLookaheadPos[2] = pt->vOrigPoint[2] - ( pt->vOrigPoint[2] - pt[1].vOrigPoint[2] ) / fLength * fBack;
		} else {
			vLookaheadPos[2] = pt->vOrigPoint[2] - ( pt->vOrigPoint[2] - pPath->vCurrPoint[2] ) / fLength * fBack;
		}
		pPath->flags &= ~( PF_COMPLETE_LOOKAHEAD | PF_ATTEMPTED_COMPLETE_LOOKAHEAD );
		Path_UpdateLookaheadAmount( pPath, vStartPos, vLookaheadPos, bReduceLookaheadAmount, fBack, i );
		return;
	}

	pPath->flags |= PF_COMPLETE_LOOKAHEAD | PF_ATTEMPTED_COMPLETE_LOOKAHEAD;
	if ( iPathLen - 1 != iNegotiationStartNode ) {
		Path_UpdateLookaheadAmount( pPath, vStartPos, pPath->pts[iNegotiationStartNode].vOrigPoint,
									bReduceLookaheadAmount, 0, iNegotiationStartNode );
	} else {
		Path_UpdateLookaheadAmount( pPath, vStartPos, pPath->vCurrPoint, bReduceLookaheadAmount, 0,
									iNegotiationStartNode );
	}
	if ( fTotal > 32768.0f ) {
		if ( pPath->fLookaheadAmount > fTotal ) {
			pPath->fLookaheadAmount = fTotal;
		}
	} else if ( pPath->fLookaheadAmount > 32768.0f ) {
		pPath->fLookaheadAmount = 32768.0f;
	}
}

/*
=================
Path_GetForwardStartPos
=================
*/
qboolean Path_GetForwardStartPos( const path_t *pPath, const float *vStartPos, float *vForwardStartPos ) {
	if ( pPath->wPathLen <= 1 ) {
		return qfalse;
	}
	if ( pPath->flags & PF_COMPLETE_LOOKAHEAD ) {
		return qfalse;
	}
	if ( pPath->fLookaheadDist > 60.0f ) {
		vForwardStartPos[0] = pPath->lookaheadDir[0] * 60.0f + vStartPos[0];
		vForwardStartPos[1] = pPath->lookaheadDir[1] * 60.0f + vStartPos[1];
		return qtrue;
	}
	vForwardStartPos[0] = pPath->lookaheadDir[0] * pPath->fLookaheadDist + vStartPos[0];
	vForwardStartPos[1] = pPath->lookaheadDir[1] * pPath->fLookaheadDist + vStartPos[1];
	return qtrue;
}

/*
=================
Path_UpdateForwardLookahead

The direction of the path beyond the lookahead point
=================
*/
static void Path_UpdateForwardLookahead( path_t *pPath, const float *vStartPos ) {
	int i;
	int bFirst;
	int iNegotiationStartNode;
	pathpoint_t *pt;
	pathpoint_t *pSeg;
	float vForwardStartPos[2];
	float vDelta[2];
	float fDot;
	float fPrevDot;
	float fLength;
	float fAmount;
	float fArea;
	float fTotal;
	float fBack;

	if ( !Path_GetForwardStartPos( pPath, vStartPos, vForwardStartPos ) ) {
		pPath->forwardLookaheadDir2D[0] = pPath->lookaheadDir[0];
		pPath->forwardLookaheadDir2D[1] = pPath->lookaheadDir[1];
		return;
	}
	vDelta[0] = pPath->vCurrPoint[0] - vForwardStartPos[0];
	vDelta[1] = pPath->vCurrPoint[1] - vForwardStartPos[1];
	if ( vDelta[1] * pPath->lookaheadDir[1] + vDelta[0] * pPath->lookaheadDir[0] > 0 ) {
		pPath->forwardLookaheadDir2D[0] = pPath->lookaheadDir[0];
		pPath->forwardLookaheadDir2D[1] = pPath->lookaheadDir[1];
		return;
	}

	iNegotiationStartNode = pPath->wNegotiationStartNode;
	bFirst = qtrue;
	for ( i = pPath->wPathLen - 2; i >= pPath->wNegotiationStartNode; i--, bFirst = qfalse ) {
		pt = &pPath->pts[i];
		vDelta[0] = pt->vOrigPoint[0] - vForwardStartPos[0];
		vDelta[1] = pt->vOrigPoint[1] - vForwardStartPos[1];
		fDot = vDelta[1] * pPath->lookaheadDir[1] + vDelta[0] * pPath->lookaheadDir[0];
		if ( fDot <= 0 ) {
			continue;
		}

		pSeg = &pPath->pts[i];
		if ( !bFirst ) {
			vDelta[0] = pSeg[1].vOrigPoint[0] - vForwardStartPos[0];
			fLength = pt->fOrigLength;
			vDelta[1] = pSeg[1].vOrigPoint[1] - vForwardStartPos[1];
		} else {
			vDelta[0] = pPath->vCurrPoint[0] - vForwardStartPos[0];
			fLength = pPath->fCurrLength;
			vDelta[1] = pPath->vCurrPoint[1] - vForwardStartPos[1];
		}
		fPrevDot = vDelta[1] * pPath->lookaheadDir[1] + vDelta[0] * pPath->lookaheadDir[0];
		fAmount = pPath->fLookaheadAmount;
		vDelta[0] = pt->vOrigPoint[0] - vForwardStartPos[0];
		vDelta[1] = pt->vOrigPoint[1] - vForwardStartPos[1];
		fArea = PM_FloatAbs( vDelta[1] * pt->fDir2D[0] - vDelta[0] * pt->fDir2D[1] );
		fTotal = ( ( fLength - fPrevDot / ( fPrevDot - fDot ) * fLength ) * fArea );
		if ( fTotal >= fAmount ) {
			fBack = ( fTotal - fAmount ) / fArea;
			pPath->forwardLookaheadDir2D[0] = pt->vOrigPoint[0] - fBack * pt->fDir2D[0] - vForwardStartPos[0];
			pPath->forwardLookaheadDir2D[1] = pt->vOrigPoint[1] - fBack * pt->fDir2D[1] - vForwardStartPos[1];
			VectorNormalize2D( pPath->forwardLookaheadDir2D );
			return;
		}
		while ( i > iNegotiationStartNode ) {
			i--;
			pt = &pPath->pts[i];
			vDelta[0] = pt->vOrigPoint[0] - vForwardStartPos[0];
			vDelta[1] = pt->vOrigPoint[1] - vForwardStartPos[1];
			fArea = PM_FloatAbs( vDelta[1] * pt->fDir2D[0] - vDelta[0] * pt->fDir2D[1] );
			fTotal += fArea * pt->fOrigLength;
			if ( fTotal < fAmount ) {
				continue;
			}
			fBack = ( fTotal - fAmount ) / fArea;
			pPath->forwardLookaheadDir2D[0] = pt->vOrigPoint[0] - fBack * pt->fDir2D[0] - vForwardStartPos[0];
			pPath->forwardLookaheadDir2D[1] = pt->vOrigPoint[1] - fBack * pt->fDir2D[1] - vForwardStartPos[1];
			VectorNormalize2D( pPath->forwardLookaheadDir2D );
			return;
		}
		pPath->forwardLookaheadDir2D[0] = pPath->pts[iNegotiationStartNode].vOrigPoint[0] - vForwardStartPos[0];
		pPath->forwardLookaheadDir2D[1] = pPath->pts[iNegotiationStartNode].vOrigPoint[1] - vForwardStartPos[1];
		VectorNormalize2D( pPath->forwardLookaheadDir2D );
		return;
	}

	pPath->forwardLookaheadDir2D[0] = pPath->lookaheadDir[0];
	pPath->forwardLookaheadDir2D[1] = pPath->lookaheadDir[1];
}

/*
=================
Path_UpdateLookahead
=================
*/
void __stdcall Path_UpdateLookahead( path_t *pPath, const float *vStartPos, int bReduceLookaheadAmount,
						   int bSubtractTrimmedAmount ) {
	int flags;
	float fDist;
	float vDelta[2];

	pPath->flags &= ~PF_LOST;
	flags = pPath->flags;
	if ( pPath->wNegotiationStartNode != pPath->wPathLen - 1 ) {
		vDelta[0] = pPath->vCurrPoint[0] - vStartPos[0];
		vDelta[1] = pPath->vCurrPoint[1] - vStartPos[1];
		if ( vDelta[1] * pPath->lookaheadDir[1] + vDelta[0] * pPath->lookaheadDir[0] <= 0 ) {
			if ( ( flags & PF_TRUNCATED ) && 4 * pPath->wPathLen <= pPath->wOrigPathLen ) {
				Path_FindPath( pPath, pPath->eTeam, vStartPos, pPath->vFinalGoal,
							   Path_AllowsObstacleNegotiation( pPath ) );
				return;
			}
			Path_TrimCompletedPath( pPath, vStartPos );
			if ( bSubtractTrimmedAmount ) {
				Path_SubtractTrimmedAmount( pPath, vStartPos );
			}
		} else if ( pPath->fLookaheadAmount >= 64.0f ) {
			Path_BacktrackCompletedPath( pPath, vStartPos );
		}
		Path_CalcLookahead( pPath, vStartPos, bReduceLookaheadAmount );
	} else {
		VectorSubtract( pPath->vCurrPoint, vStartPos, pPath->lookaheadDir );
		fDist = VectorNormalize2D( pPath->lookaheadDir );
		pPath->fLookaheadDist = fDist;
		pPath->lookaheadDir[2] = fDist != 0 ? pPath->lookaheadDir[2] / fDist : 0.0f;
		pPath->fLookaheadDistToNextNode = 0;
		pPath->lookaheadNextNode = pPath->wNegotiationStartNode;
		pPath->flags |= PF_COMPLETE_LOOKAHEAD | PF_ATTEMPTED_COMPLETE_LOOKAHEAD;
	}
	Path_UpdateForwardLookahead( pPath, vStartPos );
}

/*
=================
Path_DebugDraw
=================
*/
void Path_DebugDraw( const path_t *pPath, const float *vStartPos, int bDrawLookahead ) {
	int i;
	vec3_t vFrom;
	vec3_t vTo;

	if ( !pPath->wPathLen ) {
		return;
	}

	if ( bDrawLookahead ) {
		VectorScale( pPath->lookaheadDir, pPath->fLookaheadDist, vTo );
		VectorAdd( vStartPos, vTo, vTo );
		VectorCopy( vStartPos, vFrom );
		vFrom[2] += 16.0f;
		vTo[2] += 16.0f;
		G_DebugLine( vFrom, vTo, colorRed, 0, 0 );
	}

	VectorCopy( vStartPos, vFrom );
	vFrom[2] += 16.0f;
	i = pPath->wPathLen - 1;
	VectorCopy( pPath->vCurrPoint, vTo );
	vTo[2] += 16.0f;
	if ( i != pPath->wNegotiationStartNode - 1 ) {
		G_DebugLine( vFrom, vTo, colorBlue, 0, 0 );
	} else {
		G_DebugLine( vFrom, vTo, colorCyan, 0, 0 );
	}
	VectorCopy( vTo, vFrom );
	while ( i ) {
		i--;
		vTo[0] = pPath->pts[i].vOrigPoint[0];
		vTo[1] = pPath->pts[i].vOrigPoint[1];
		vTo[2] = pPath->pts[i].vOrigPoint[2] + 16.0f;
		if ( i != pPath->wNegotiationStartNode - 1 ) {
			G_DebugLine( vFrom, vTo, colorBlue, 0, 0 );
		} else {
			G_DebugLine( vFrom, vTo, colorCyan, 0, 0 );
		}
		VectorCopy( vTo, vFrom );
	}
}

/*
=================
Path_CalcDanger

How much the enemies that can see each path node scare self there
=================
*/
void __stdcall Path_CalcDanger( const path_t *pPath, actor_t *self, float *fDanger ) {
	int i;
	int iTeamFlags;
	int nodeNum;
	int pathNodeNum;
	team_t eEnemyTeam;
	sentient_t *pEnemy;
	pathnode_t *pNode;
	vec3_t vEnemyPos;
	float fDist;

	memset( fDanger, 0, ( pPath->wPathLen - 1 ) * sizeof( float ) );
	eEnemyTeam = Sentient_EnemyTeam( self->sentient->eTeam );
	if ( !eEnemyTeam ) {
		return;
	}
	iTeamFlags = 1 << eEnemyTeam;
	for ( pEnemy = Sentient_FirstSentient( iTeamFlags ); pEnemy; pEnemy = Sentient_NextSentient( pEnemy, iTeamFlags ) ) {
		pNode = Sentient_NearestNode( pEnemy, NULL, NULL, 0 );
		if ( !pNode ) {
			continue;
		}
		nodeNum = pNode - g_path.nodes;
		VectorCopy( pEnemy->ent->r.currentOrigin, vEnemyPos );
		for ( i = pPath->wPathLen - 2; i >= 0; i-- ) {
			if ( pPath->pts[i].iNodeNum < 0 ) {
				continue;
			}
			if ( pPath->pts[i].iNodeNum != nodeNum && !Path_ExpandedNodeNumsVisible( pPath->pts[i].iNodeNum, nodeNum ) ) {
				continue;
			}
			fDist = ( VectorDistance( pPath->pts[i].vOrigPoint, vEnemyPos ) );
			fDanger[i] += Sentient_GetScarinessForDistance( pEnemy, self->sentient, fDist );
		}
	}
}

/*
=================
Path_GetMaxDanger
=================
*/
float Path_GetMaxDanger( const path_t *pPath, actor_t *self ) {
	int i;
	float fMaxDanger;
	float fDanger[PATH_MAX_POINTS];

	Path_CalcDanger( pPath, self, fDanger );
	fMaxDanger = 0;
	for ( i = pPath->wPathLen - 2; i >= 0; i-- ) {
		if ( fMaxDanger < fDanger[i] ) {
			fMaxDanger = fDanger[i];
		}
	}
	return fMaxDanger;
}

/*
=================
Path_TrimToSafety

Cuts the path before the first node too dangerous for self's bravery
=================
*/
int Path_TrimToSafety( path_t *pPath, actor_t *self ) {
	int i;
	int iTrimCount;
	float fMaxDanger;
	float fDanger[PATH_MAX_POINTS];

	Path_CalcDanger( pPath, self, fDanger );
	fMaxDanger = self->bravery * 0.2f;
	for ( i = pPath->wPathLen - 2; i >= 0; i-- ) {
		if ( fDanger[i] > fMaxDanger ) {
			iTrimCount = pPath->wPathLen - i;
			if ( !i ) {
				Actor_ClearPath( self );
			} else {
				Path_TrimLastNodes( pPath, iTrimCount );
			}
			return iTrimCount;
		}
	}
	return 0;
}

/*
=================
Path_ApproxDist
=================
*/
float Path_ApproxDist( const path_t *pPath ) {
	int i;
	float fDist;

	if ( !pPath->wPathLen ) {
		return 0;
	}
	fDist = pPath->fLookaheadDistToNextNode + pPath->fLookaheadDist;
	if ( pPath->lookaheadNextNode != pPath->wNegotiationStartNode ) {
		i = pPath->lookaheadNextNode - 1;
		if ( i == pPath->wPathLen - 2 ) {
			fDist += pPath->fCurrLength;
			i--;
		}
		for ( ; i >= pPath->wNegotiationStartNode; i-- ) {
			fDist += pPath->pts[i].fOrigLength;
		}
	}
	return fDist;
}

/*
=================
Path_AllowedStancesForPath
=================
*/
int Path_AllowedStancesForPath( const path_t *pPath ) {
	int i;

	i = pPath->wPathLen - 1;
	if ( pPath->vCurrPoint[0] != pPath->pts[i].vOrigPoint[0] || pPath->vCurrPoint[1] != pPath->pts[i].vOrigPoint[1]
		 || pPath->vCurrPoint[2] != pPath->pts[i].vOrigPoint[2] ) {
		i--;
	}
	for ( ; i >= pPath->wNegotiationStartNode; i-- ) {
		if ( pPath->pts[i].iNodeNum >= 0 ) {
			break;
		}
	}
	if ( i < pPath->wNegotiationStartNode ) {
		i = pPath->wPathLen - 1;
		if ( pPath->pts[i].iNodeNum < 0 ) {
			return 7;
		}
	}

	return Path_AllowedStancesForNode( &g_path.nodes[pPath->pts[i].iNodeNum] );
}

/*
=================
Path_AttemptDodge

Bends the path around an obstacle: from vDodgeStart toward vDodgeEnd, then back
onto the path at point iRejoinNode or at the lookahead point
=================
*/
qboolean __stdcall Path_AttemptDodge( path_t *pPath, const float *vStartPos, const float *vDodgeStart,
							const float *vDodgeEnd, int iRejoinNode, int iDodgeEntity, int entityIgnore,
							int mask, int bUseLookahead ) {
	int iTrim;
	pathpoint_t *pt;
	float fDist;
	float fFrac;
	float vDir[2];
	vec3_t vTraceEndPos;
	vec3_t vLookaheadPos;
	vec3_t vTraceEnd2;

	if ( !Path_PredictionTrace( vStartPos, vDodgeStart, iDodgeEntity, entityIgnore, mask, vTraceEndPos ) ) {
		return qfalse;
	}
	if ( !Path_PredictionTrace( vDodgeStart, vDodgeEnd, iDodgeEntity, entityIgnore, mask, vTraceEndPos ) ) {
		vDir[0] = vDodgeEnd[0] - vDodgeStart[0];
		vDir[1] = vDodgeEnd[1] - vDodgeStart[1];
		if ( VectorNormalize2D( vDir ) <= 15.0f ) {
			return qfalse;
		}
		vTraceEndPos[0] = vTraceEndPos[0] - vDir[0] * 15.0f;
		vTraceEndPos[1] = vTraceEndPos[1] - vDir[1] * 15.0f;
	}

	pt = &pPath->pts[iRejoinNode];
	if ( iRejoinNode >= pPath->wNegotiationStartNode
		 && Path_PredictionTrace( vTraceEndPos, pt->vOrigPoint, iDodgeEntity, entityIgnore, mask, vTraceEnd2 ) ) {
		iTrim = iRejoinNode - ( PATH_MAX_POINTS - 3 );
		if ( iTrim > 0 ) {
			Path_TrimLastNodes( pPath, iTrim );
			pt -= iTrim;
			iRejoinNode -= iTrim;
		}
	} else {
		if ( !bUseLookahead ) {
			return qfalse;
		}
		iRejoinNode = pPath->lookaheadNextNode;
		fDist = pPath->fLookaheadDistToNextNode;
		vLookaheadPos[0] = pPath->lookaheadDir[0] * pPath->fLookaheadDist + vStartPos[0];
		vLookaheadPos[1] = pPath->lookaheadDir[1] * pPath->fLookaheadDist + vStartPos[1];
		pt = &pPath->pts[iRejoinNode];
		vLookaheadPos[2] = pt->vOrigPoint[2];
		if ( !Path_PredictionTrace( vTraceEndPos, vLookaheadPos, iDodgeEntity, entityIgnore, mask, vTraceEnd2 ) ) {
			return qfalse;
		}
		iTrim = iRejoinNode - ( PATH_MAX_POINTS - 4 );
		if ( iTrim > 0 ) {
			Path_TrimLastNodes( pPath, iTrim );
			pt -= iTrim;
			iRejoinNode -= iTrim;
		}
		iRejoinNode++;
		pt[1].vOrigPoint[0] = pt->vOrigPoint[0] - fDist * pt->fDir2D[0];
		pt[1].vOrigPoint[1] = pt->vOrigPoint[1] - fDist * pt->fDir2D[1];
		fFrac = ( pt->vOrigPoint[2] - pt[1].vOrigPoint[2] ) / pt->fOrigLength;
		pt->fOrigLength = fDist;
		pt[1].vOrigPoint[2] = pt->vOrigPoint[2] - fFrac * fDist;
		pt++;
		pPath->lookaheadNextNode = iRejoinNode;
		pPath->fLookaheadDistToNextNode = 0;
		pt->iNodeNum = -1;
	}

	if ( pt->vOrigPoint[0] != vTraceEndPos[0] || pt->vOrigPoint[1] != vTraceEndPos[1] ) {
		pt->fOrigLength = Path_GetPathDir( pt->fDir2D, vTraceEndPos, pt->vOrigPoint );
		iRejoinNode++;
		VectorCopy( vTraceEndPos, pPath->pts[iRejoinNode].vOrigPoint );
		pPath->pts[iRejoinNode].iNodeNum = -1;
	}
	fDist = Path_GetPathDir( pPath->pts[iRejoinNode].fDir2D, vDodgeStart, vTraceEndPos );
	pPath->pts[iRejoinNode].fOrigLength = fDist;
	pPath->fCurrLength = fDist;
	iRejoinNode++;
	VectorCopy( vDodgeStart, pPath->pts[iRejoinNode].vOrigPoint );
	VectorCopy( vDodgeStart, pPath->vCurrPoint );
	pPath->pts[iRejoinNode].iNodeNum = -1;
	pPath->pts[iRejoinNode].fOrigLength = 0;
	pPath->pts[iRejoinNode].fDir2D[0] = 0;
	pPath->pts[iRejoinNode].fDir2D[1] = 0;
	pPath->flags &= ~( PF_COMPLETE_LOOKAHEAD | PF_LOOKAHEAD_GROWING | PF_ATTEMPTED_COMPLETE_LOOKAHEAD );
	pPath->wPathLen = iRejoinNode + 1;
	pPath->wOrigPathLen = iRejoinNode + 1;
	pPath->wDodgeCount = 2;
	Path_TransferLookahead( pPath, vStartPos );
	return qtrue;
}

/*
=================
Path_MayFaceEnemy

qtrue if the path ahead is straight and flat enough to walk it facing the enemy
=================
*/
qboolean Path_MayFaceEnemy( const path_t *pPath, const float *vEnemyDir, const float *vOrigin ) {
	int iTimeSincePath;
	int iNextNode;
	int i;
	float vDelta[2];
	float fFacing;
	float fDist;
	float fMaxDeltaZSqrd;
	float fDeltaZ;
	float fDot;
	float fPrevDot;

	iTimeSincePath = level.time - pPath->iPathTime;
	if ( iTimeSincePath < 300 || !Path_DistanceGreaterThan( pPath, 128.0f ) ) {
		return qtrue;
	}

	fFacing = ( vEnemyDir[1] * pPath->lookaheadDir[1] + pPath->lookaheadDir[0] * vEnemyDir[0] + 1.0f ) * 0.5f;
	fDist = 72.0f - fFacing * 48.0f;
	if ( pPath->fLookaheadDist < fDist ) {
		return qfalse;
	}
	if ( iTimeSincePath >= fFacing * 4500.0f + 500.0f ) {
		return qfalse;
	}

	iNextNode = pPath->lookaheadNextNode;
	fMaxDeltaZSqrd = ( 12.0f - fFacing * 6.0f ) * ( 12.0f - fFacing * 6.0f );
	fDeltaZ = pPath->vCurrPoint[2] - vOrigin[2];
	if ( iNextNode == pPath->wPathLen - 1 ) {
		fDeltaZ = fDeltaZ / pPath->fLookaheadDist * fDist + vOrigin[2] - vOrigin[2];
		if ( fDeltaZ * fDeltaZ > fMaxDeltaZSqrd ) {
			return qfalse;
		}
		return qtrue;
	} else {
		if ( fDeltaZ * fDeltaZ > fMaxDeltaZSqrd ) {
			return qfalse;
		}
		i = pPath->wPathLen - 1;
		vDelta[0] = pPath->pts[i].vOrigPoint[0] - vOrigin[0];
		vDelta[1] = pPath->pts[i].vOrigPoint[1] - vOrigin[1];
		fPrevDot = vDelta[1] * pPath->lookaheadDir[1] + vDelta[0] * pPath->lookaheadDir[0] - fDist;
		if ( fPrevDot > 0 ) {
			return qtrue;
		}
		for ( i--; ; i-- ) {
			if ( i < iNextNode ) {
				return qtrue;
			}
			vDelta[0] = pPath->pts[i].vOrigPoint[0] - vOrigin[0];
			vDelta[1] = pPath->pts[i].vOrigPoint[1] - vOrigin[1];
			fDot = vDelta[1] * pPath->lookaheadDir[1] + vDelta[0] * pPath->lookaheadDir[0] - fDist;
			if ( fDot > 0 ) {
				break;
			}
			fDeltaZ = pPath->pts[i].vOrigPoint[2] - vOrigin[2];
			if ( fDeltaZ * fDeltaZ > fMaxDeltaZSqrd ) {
				return qfalse;
			}
			fPrevDot = fDot;
		}
		fDeltaZ = ( pPath->pts[i].vOrigPoint[2] - pPath->pts[i + 1].vOrigPoint[2] ) * fPrevDot / ( fPrevDot - fDot )
				+ pPath->pts[i + 1].vOrigPoint[2] - vOrigin[2];
	}
	if ( fDeltaZ * fDeltaZ > fMaxDeltaZSqrd ) {
		return qfalse;
	}
	return qtrue;
}

/*
=================
Path_ContainsBadPlaceLink
=================
*/
qboolean __stdcall Path_ContainsBadPlaceLink( const path_t *pPath, team_t eTeam ) {
	int i;

	for ( i = pPath->wPathLen - 2; i >= 0; i-- ) {
		if ( pPath->pts[i].iNodeNum >= 0 && pPath->pts[i + 1].iNodeNum >= 0
			 && Path_IsBadPlaceLink( pPath->pts[i + 1].iNodeNum, pPath->pts[i].iNodeNum, eTeam ) ) {
			return qtrue;
		}
	}
	return qfalse;
}
