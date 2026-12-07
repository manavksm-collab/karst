(fn Update_PropertiesFromCharacter ()
  (bind owner (Animation|GetOwningActor))
  (bind cmc (Footie|FootieMovement owner))
  (bind rot (Transformation|GetActorRotation :self owner))
  (Variables|EssentialValues|SetCharacterProperties
    (Utilities|Struct|MakeSCharacterPropertiesforAnimation
      :RotationMode_5_09FB56C54CBB02C7BA2238AF05967717 (Utilities|Enum|BytetoEnumE_RotationMode (Math|Conversions|ToByte(Boolean) (not (Footie|FootieFacesMovement owner))))
      :Gait_12_F5E602A54C3D796AEF369F97F8840DFA (Utilities|Enum|BytetoEnumE_Gait (Math|Conversions|ToByte(Integer) (select (Footie|FootieSprinting owner) 2 (select (Footie|FootieWalking owner) 0 1))))
      :ActorTransform_16_F865FEEB42A03F0C9D1B7F8D29ACD19F (Transformation|GetActorTransform :self owner)
      :Velocity_19_E4BA1C9D46E4A6BAC5DD63A4A1A93BE0 (Transformation|GetVelocity :self owner)
      :InputAcceleration_21_5C93A8BB46763C31AC835FA9A3C9FE88 (Pawn|Components|CharacterMovement|GetCurrentAcceleration :self cmc)
      :CurrentMaxAcceleration_24_A51F19184F2BACEE0F3F85A780F122D6 (Pawn|Components|CharacterMovement|GetMaxAcceleration :self cmc)
      :CurrentMaxDeceleration_26_F675EA284CC1A5123C84449BAA351B9A (Class|CharacterMovementComponent|GetBrakingDecelerationWalking :self cmc)
      :OrientationIntent_49_38FB872B46ADBB0ED766758157174BB1 rot
      :AimingRotation_29_9817B3384AC40E67F1E5E39238ADEEEA rot
      :GroundNormal_58_F7B6873B4C61B0EC85BAA2B8F1340DDA "0, 0, 1")))
