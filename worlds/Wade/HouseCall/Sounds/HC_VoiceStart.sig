AudioSignalResClass {
 Inputs {
  IOPItemInputClass {
   id 1
   name "VoiceStart"
   tl 0 0
   children {
    4
   }
   valueMax 100000
  }
  IOPItemInputClass {
   id 2
   name "Extra"
   tl 0 177
   children {
    4
   }
  }
 }
 Ops {
  IOPItemOpSumClass {
   id 4
   name "Sum"
   tl 229 84
   children {
    3
   }
   inputs {
    ConnectionClass connection {
     id 2
     port 0
    }
    ConnectionClass connection {
     id 1
     port 0
    }
   }
  }
 }
 Outputs {
  IOPItemOutputClass {
   id 3
   name "Start"
   tl 450 81
   input 4
  }
 }
 compiled IOPCompiledClass {
  visited {
   133 5 11 6
  }
  ins {
   IOPCompiledIn {
    data {
     1 3
    }
   }
   IOPCompiledIn {
    data {
     1 3
    }
   }
  }
  ops {
   IOPCompiledOp {
    data {
     1 2 4 65536 0 0 0
    }
   }
  }
  outs {
   IOPCompiledOut {
    data {
     0
    }
   }
  }
  processed 4
  version 2
 }
}
