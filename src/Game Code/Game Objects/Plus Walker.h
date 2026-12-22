#ifndef PLUS_WALKER_H
#define PLUS_WALKER_H

struct sInitSkeleton;
class cModel;
class cSkeleton;
class cGeneralMobile;

// PLUS: the Martian walkers of the scenery (cLegoStomperMech) as more bodies of the played mech (/playas redmech |
// hopper | beast). Only a human driver's cLegoMechRacer reads this; the computer's boss mech is as the original's.
namespace PlusWalker
{
struct sModel {
	const char* m_Name;          // the /playas name
	sInitSkeleton* m_pDesc;      // the body: model and skeleton files
	int m_Backwards;             // the model faces the other way (the beast: claws and clip point to -z)
	float m_Scale;               // of the scenery walker's size: at 1 they are bigger than the tracks' houses
	float m_Speed;               // units a second at a full run
	float m_AnimSpeed;           // playback rate of the run clip at a full run
	float m_CamDistance;         // ProcessNormalRacerCamera (the boss mech: 20)
	float m_CamHeight;           // (the boss mech: 1)
	const char* m_Sounds[6];     // footstep sound files
	int m_NumSteps;
	float m_StepFrame[6];        // the run clip's frame (30 a second) at which sound i plays
};

extern const sModel* Selected; // 0: the boss mech
extern const cSkeleton* Turned; // the body drawn turned half round (cSkeleton::RefreshSkeletonForNewFrame), or 0

extern const cGeneralMobile* Body; // the played walker's body (boss mech and Berg too), or 0: cCheckPoint's height

void Select(const char* p_name); // of /playas; a name of none of these selects 0

// The body's own copy of its model (drawn skin, bounds, collision shape) and its bones at p_scale; once per load,
// the model before the body is added to the collision world.
void ScaleModel(cModel* p_model, float p_scale);
void ScaleBones(cSkeleton* p_skeleton, float p_scale);
} // namespace PlusWalker

#endif // PLUS_WALKER_H
